#include "cpu_common.h"

/* 每个阶段通过 CPU 结构体中的暂存值传递数据。请补全以下六个阶段。 */
void fetch(CPU *cpu)
{
    uint64_t byte0 = read_mem(cpu, cpu->pc, 1);

    if (cpu->stat != AOK) return;  //即stat = ADR时地址错误，不能进行后续读取，返回。
    cpu->icode = (int)(byte0 >> 4);
    cpu->ifun = (int)(byte0 & 15);
    switch (cpu->icode) {
	case I_HALT:
	case I_NOP:
	case I_RRMOVQ:
	case I_IRMOVQ:
	case I_RMMOVQ:
	case I_MRMOVQ:
	case I_ALU:
	case I_JMP:
	case I_CALL:
	case I_RET:
	case I_PUSHQ:
	case I_POPQ:
    		/* 是合法 icode */
    		break;
	default: //不是上面的情况，说明icode不是正确的，错误。	
                cpu->stat = INS; //非法指令。
    }
    if (cpu->icode == I_ALU && (cpu->ifun < 0 || cpu->ifun > 3)) {
        cpu->stat = INS;
    }
    if (cpu->icode == I_JMP && (cpu->ifun < 0 || cpu->ifun > 6)) {
        cpu->stat = INS;
    }
    if (cpu->icode == I_RRMOVQ && (cpu->ifun < 0 || cpu->ifun > 6)) {
        cpu->stat = INS;
    }
    if (cpu->icode != I_ALU && cpu->icode != I_JMP && cpu->icode != I_RRMOVQ && cpu->ifun != 0){
        cpu->stat = INS;
    }
    if (cpu->stat != AOK) return;

    if (cpu->icode == I_HALT) {
        cpu->stat = HLT;
	return;
    }

    switch (cpu->icode) {
        case I_RRMOVQ:
        case I_ALU:
        case I_PUSHQ:
        case I_POPQ:
	    {    
		uint64_t byte1 = read_mem(cpu, cpu->pc + 1, 1);  
	        //读取失败后，立刻返回。
		if (cpu->stat != AOK) return;
		cpu->rA = (int)(byte1 >> 4);	
	        cpu->rB = (int)(byte1 & 15);
		//注意：后续需要计算valP.
		cpu->valP = (cpu->pc) + 2;
		break;
	    }
	case I_IRMOVQ:
        case I_RMMOVQ:
        case I_MRMOVQ:
	    {
	        uint64_t byte1 = read_mem(cpu, cpu->pc + 1, 1);
		if (cpu->stat != AOK) return;

		cpu->rA = (int)(byte1 >> 4);
		cpu->rB = (int)(byte1 & 15);
		uint64_t byte2 = read_mem(cpu, cpu->pc + 2, 8);
		if (cpu->stat != AOK) return;

		cpu->valC = byte2;
		cpu->valP = (cpu->pc) + 10;
                break;
	    }  
	case I_JMP:
	case I_CALL:
            {
	        uint64_t byte1 = read_mem(cpu, cpu->pc + 1, 8);
                if (cpu->stat != AOK) return;
		cpu->valC = byte1;
		cpu->valP = (cpu->pc) + 9;
                break;
	    }

	case I_NOP:
	case I_RET:
	    {
	        cpu->valP = (cpu->pc) + 1;
		break;
	    }	
    }
    return;

    /* TODO: 校验指令和寄存器编码，处理 halt，读取寄存器字节和立即数，计算 valP。
       完成实现后删除下面的占位状态。 */
}

void decode(CPU *cpu)
{
    /* TODO: 根据指令选择源寄存器，将读取的值写入 valA 和 valB。
       栈操作隐式使用 RSP，RNONE 对应的值为 0。 */
    switch(cpu->icode){
    	case I_RRMOVQ:
	case I_RMMOVQ:
	case I_ALU:
	case I_PUSHQ:
	        cpu->valA = cpu->reg[cpu->rA];
		break;
	case I_POPQ:
	case I_RET:
		cpu->valA = cpu->reg[RSP];
                break;
        default:
		//此时不需要读取valA，就不操作。
		break;
    }

    //计算valB的值：
    switch(cpu->icode) {
	case I_MRMOVQ:
	case I_RMMOVQ: 
	case I_ALU:
		cpu->valB = cpu->reg[cpu->rB];
		break;
	case I_PUSHQ:
	case I_POPQ:
	case I_CALL:
	case I_RET:
		cpu->valB = cpu->reg[RSP];
		break;
	default:
		//不需要操作
		break;	
    }
    
}

void execute(CPU *cpu)
{
    /* TODO: 选择 ALU 操作数并计算 valE。OPq 更新 ZF、SF、OF。
       条件传送和跳转使用 check_cond 计算 cnd。使用无符号运算实现 64 位回绕。 */
	//读取操作将结果写入 valM。
    uint64_t aluA = 0; //初始化成0方便维护。
    int needsAlu = 1;
    switch(cpu->icode) {
        case I_RRMOVQ:
        case I_ALU:
            aluA = cpu->valA;
            break;
        case I_IRMOVQ:
        case I_RMMOVQ:
        case I_MRMOVQ:
            aluA = cpu->valC;
            break;
        case I_CALL:
        case I_PUSHQ:
       	    aluA = -8;
            break;
        case I_RET:
        case I_POPQ:
            aluA = 8;
            break;
    //其它情况下，不需要alu:
        default:
            needsAlu = 0;
	}
    uint64_t aluB;
    switch(cpu->icode) {
        case I_MRMOVQ:
	case I_RMMOVQ:
	case I_ALU:
	case I_CALL:
	case I_PUSHQ:
	case I_RET:
	case I_POPQ:
	    aluB = cpu->valB;
	    break;
    	case I_IRMOVQ:
	case I_RRMOVQ:
	    aluB = 0;
	    break;
	default:
	    needsAlu = 0;
            break;	    
    }

    if (needsAlu) {
    	if(cpu->icode == I_ALU) {
	    switch(cpu->ifun) {
		    //注意：要更新CC码。
	        case 0:
		    cpu->valE = aluB + aluA;
                    //sf和of的代码
		    cpu->of = ((~(aluB ^ aluA)) & (cpu->valE ^ aluB)) >> 63; 
		    break;
	    	case 1:
		    cpu->valE = aluB - aluA;
		    cpu->of = ((aluB ^ aluA) & (aluB ^ cpu->valE)) >> 63;
		    // 1 0 0 或者 0 1 1;
		    break;
		case 2:
                    cpu->valE = aluB & aluA;
		    cpu->of = 0;
		    //不会溢出
		    break;
		case 3:
		    cpu->valE = aluB ^ aluA;
		    cpu->of = 0;
	    	    //不会溢出			    
		    break;
		default:
		    //前面应该已经报错了，其实到不了。
		    //就不写内容
		    break;			    
	    }
	    if (cpu->valE == 0){
	        cpu->zf = 1;
	    }
	    else {
	    	cpu->zf = 0;
	    }

	    if (((cpu->valE) >> 63) & 1) {
	        cpu->sf = 1;
	    }
	    else {
	        cpu->sf = 0;
	    }
	    
	}
	else {
	    cpu->valE = aluB + aluA;
	    //这些不更新CC码。
	}
    }

    if (cpu->icode == I_RRMOVQ || cpu->icode == I_JMP) {
        cpu->cnd = check_cond(cpu, cpu->ifun);
    }
    
    			
    
}

void memory_stage(CPU *cpu)
{
    uint64_t temp;	
    /* TODO: 根据指令访问内存。pushq 写入 valA，call 写入 valP。
       读取操作将结果写入 valM，使用 read_mem 和 write_mem 检查地址。 */
    switch(cpu->icode) {
        case I_POPQ:
	case I_RET:	
	    temp = read_mem(cpu, cpu->valA, 8);
	    if (cpu->stat != AOK) {
	        cpu->valM = 0;
		return;
	    }
	    cpu->valM = temp;
	    break;
	case I_CALL:
	    write_mem(cpu, cpu->valE, 8, cpu->valP);
	    if (cpu->stat != AOK) return;
            break;
	case I_PUSHQ:
	case I_RMMOVQ:    
	    write_mem(cpu, cpu->valE, 8, cpu->valA);
	    if (cpu->stat != AOK) return;
	    break; 
	case I_MRMOVQ:
	    temp = read_mem(cpu, cpu->valE, 8);
	    if (cpu->stat != AOK) {
		 cpu->valM = 0;   
		 return;
	    };
	    cpu->valM = temp;    
	    break;
	default:
            break; //其它的不需要读写内存。	    
    } 
   
}

void write_back(CPU *cpu)
{
    /* TODO: 选择 dstE、dstM 并写入寄存器。
       若两者均为 RSP，valM 应覆盖 valE。 */
    int dstE, dstM;
    switch(cpu->icode){
        case I_ALU:
	case I_IRMOVQ: 	
	    dstE = cpu->rB;
	    dstM = RNONE;
            break;
	case I_RRMOVQ:
	    //cpu->cnd = check_cond(cpu, cpu->ifun); 
            if (cpu->cnd) {
	        dstE = cpu->rB;
	    }
	    else {
	        dstE = RNONE;
	    }	    
	    dstM = RNONE;
	    break;
	case I_MRMOVQ:
	    dstM = cpu->rA;
	    dstE = RNONE;
	    break;
        case I_POPQ:
	    dstM = cpu->rA;
	    dstE = RSP; 
            break;
	case I_RET:
	    dstM = RNONE;
	    dstE = RSP; 
            break;	    
	case I_PUSHQ:
	    dstM = RNONE;
            dstE = RSP;
	    break;
	case I_CALL:
	    dstM = RNONE;
	    dstE = RSP;
	    break;
	
	default:
	    dstM = RNONE;
	    dstE = RNONE;  
	    break;
    }
    if (dstM == RSP && dstE == RSP) {
        //这只可能是是popq导致的，说明是popq %rsp
	//我们要保证%rsp的最终值在这种情况下，是旧指针上的内存值。
	cpu->reg[RSP] = cpu->valM;
    } 
    else{
        if (dstM != RNONE) {
	    cpu->reg[dstM] = cpu->valM;
	}
	if (dstE != RNONE) {
	    cpu->reg[dstE] = cpu->valE;
	}
    }
    return;
}

void update_pc(CPU *cpu)
{
    /* TODO: 按 call、[条件跳转、ret 或顺序执行选择下一条指令的地址。 */	
    switch(cpu->icode) {
        case I_CALL:
	    cpu->pc = cpu->valC;
	    break;
	case I_JMP:
	    //cpu->cnd = check_cond(cpu, cpu->ifun);
	    if (cpu->cnd) {
	        cpu->pc = cpu->valC;
	    }
	    else {
	        cpu->pc = cpu->valP;
	    }
	    break;
	case I_RET:
	    cpu->pc = cpu->valM;
	    break;
	default:
	    cpu->pc = cpu->valP;
	    break;    
    }
}
