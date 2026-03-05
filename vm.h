#ifndef _VM_H
#define _VM_H

#define VM_NUM_THREADS 64
#define VM_NUM_VARIABLES 256
#define VM_NO_SETVEC_REQUESTED 0xFFFF
#define VM_INACTIVE_THREAD    0xFFFF


enum ScriptVars 
{
    VM_VARIABLE_RANDOM_SEED          = 0x3C,
    
    VM_VARIABLE_LAST_KEYCHAR         = 0xDA,

    VM_VARIABLE_HERO_POS_UP_DOWN     = 0xE5,

    VM_VARIABLE_MUS_MARK             = 0xF4,

    VM_VARIABLE_SCROLL_Y             = 0xF9, // = 239
    VM_VARIABLE_HERO_ACTION          = 0xFA,
    VM_VARIABLE_HERO_POS_JUMP_DOWN   = 0xFB,
    VM_VARIABLE_HERO_POS_LEFT_RIGHT  = 0xFC,
    VM_VARIABLE_HERO_POS_MASK        = 0xFD,
    VM_VARIABLE_HERO_ACTION_POS_MASK = 0xFE,
    VM_VARIABLE_PAUSE_SLICES         = 0xFF
};

typedef struct {
    unsigned short  threadPtr;
    unsigned short  requestedThreadPtr;
    unsigned char   isActive;
    unsigned char   requestedIsActive;
} VmThread;

typedef struct {
    unsigned int ptr;
    unsigned char *data;
} VmPtr;

typedef struct {
    VmThread        threads[VM_NUM_THREADS];
    short           variables[VM_NUM_VARIABLES];

    unsigned char   stackPtr;
    unsigned short  scriptStackCalls[VM_NUM_VARIABLES];

    unsigned char   gotoNextThread;
    unsigned char   currentThread;

    VmPtr           scriptPtr;
} Vm;

#define FETCH_BYTE()    (vm->scriptPtr.data[vm->scriptPtr.ptr++])
#define FETCH_SHORT()   ((vm->scriptPtr.data[vm->scriptPtr.ptr++] << 8) | (vm->scriptPtr.data[vm->scriptPtr.ptr++]))

typedef void (*VmOpcode)(Vm *vm);

typedef void (*DisOpcode)(VmPtr *ptr,int pass);

void VM_Init(Vm *vm);
void VM_checkThreadRequests(Vm *vm);
void VM_hostFrame(Vm *vm);
void VM_initForPart(Vm *vm, unsigned short partId);
void VM_inp_updatePlayer(Vm *vm);

void op_movConst(Vm *vm);
void op_mov(Vm *vm);
void op_add(Vm *vm);
void op_addConst(Vm *vm);
void op_call(Vm *vm);
void op_ret(Vm *vm);
void op_pauseThread(Vm *vm);
void op_jmp(Vm *vm);
void op_setSetVect(Vm *vm);
void op_jnz(Vm *vm);
void op_condJmp(Vm *vm);
void op_setPalette(Vm *vm);
void op_resetThread(Vm *vm);
void op_selectVideoPage(Vm *vm);
void op_fillVideoPage(Vm *vm);
void op_copyVideoPage(Vm *vm);
void op_blitFramebuffer(Vm *vm);
void op_killThread(Vm *vm);
void op_drawString(Vm *vm);
void op_sub(Vm *vm);
void op_and(Vm *vm);
void op_or(Vm *vm);
void op_shl(Vm *vm);
void op_shr(Vm *vm);
void op_playSound(Vm *vm);
void op_updateMemList(Vm *vm);
void op_playMusic(Vm *vm);

void dis_movConst(VmPtr *ptr,int pass);
void dis_mov(VmPtr *ptr,int pass);
void dis_add(VmPtr *ptr,int pass);
void dis_addConst(VmPtr *ptr,int pass);
void dis_call(VmPtr *ptr,int pass);
void dis_ret(VmPtr *ptr,int pass);
void dis_pauseThread(VmPtr *ptr,int pass);
void dis_jmp(VmPtr *ptr,int pass);
void dis_setSetVect(VmPtr *ptr,int pass);
void dis_jnz(VmPtr *ptr,int pass);
void dis_condJmp(VmPtr *ptr,int pass);
void dis_setPalette(VmPtr *ptr,int pass);
void dis_resetThread(VmPtr *ptr,int pass);
void dis_selectVideoPage(VmPtr *ptr,int pass);
void dis_fillVideoPage(VmPtr *ptr,int pass);
void dis_copyVideoPage(VmPtr *ptr,int pass);
void dis_blitFramebuffer(VmPtr *ptr,int pass);
void dis_killThread(VmPtr *ptr,int pass);
void dis_drawString(VmPtr *ptr,int pass);
void dis_sub(VmPtr *ptr,int pass);
void dis_and(VmPtr *ptr,int pass);
void dis_or(VmPtr *ptr,int pass);
void dis_shl(VmPtr *ptr,int pass);
void dis_shr(VmPtr *ptr,int pass);
void dis_playSound(VmPtr *ptr,int pass);
void dis_updateMemList(VmPtr *ptr,int pass);
void dis_playMusic(VmPtr *ptr,int pass);

void disassemble(Vm *vm);

#endif