#include "beebScreen/beebScreen.h"

#include "vm.h"
#include "video.h"
#include "resource.h"
#include "data.h"
#include "sys.h"

VmOpcode opCodes[] = {
    op_movConst,
    op_mov,
    op_add,
    op_addConst,
    op_call,
    op_ret,
    op_pauseThread,
    op_jmp,
    op_setSetVect,
    op_jnz,
    op_condJmp,
    op_setPalette,
    op_resetThread,
    op_selectVideoPage,
    op_fillVideoPage,
    op_copyVideoPage,
    op_blitFramebuffer,
    op_killThread,
    op_drawString,
    op_sub,
    op_and,
    op_or,
    op_shl,
    op_shr,
    op_playSound,
    op_updateMemList,
    op_playMusic
};

DisOpcode disCodes[] = {
    dis_movConst,
    dis_mov,
    dis_add,
    dis_addConst,
    dis_call,
    dis_ret,
    dis_pauseThread,
    dis_jmp,
    dis_setSetVect,
    dis_jnz,
    dis_condJmp,
    dis_setPalette,
    dis_resetThread,
    dis_selectVideoPage,
    dis_fillVideoPage,
    dis_copyVideoPage,
    dis_blitFramebuffer,
    dis_killThread,
    dis_drawString,
    dis_sub,
    dis_and,
    dis_or,
    dis_shl,
    dis_shr,
    dis_playSound,
    dis_updateMemList,
    dis_playMusic
};

void VM_Init(Vm *vm)
{
    memset(vm->variables, 0, sizeof(vm->variables));
    vm->variables[0x54] = 0x01;
    vm->variables[VM_VARIABLE_RANDOM_SEED] = beebScreen_GetFrameCounter();

    vm->variables[0xBC] = 0x10;
    vm->variables[0xC6] = 0x80;
    vm->variables[0xF2] = 4000;

    vm->variables[0xDC] = 33;

    //player->_markVar = &vm->variables[VM_VARIABLE_MUS_MARK];
}

void op_movConst(Vm *vm)
{
    unsigned char variableId = FETCH_BYTE();
    int16_t value = FETCH_SHORT();
    vm->variables[variableId] = value;
}

void op_mov(Vm *vm)
{
    unsigned char dstVariableId = FETCH_BYTE();
    unsigned char srcVariableId = FETCH_BYTE();
    vm->variables[dstVariableId] = vm->variables[srcVariableId];
}

void op_add(Vm *vm)
{
    unsigned char dstVariableId = FETCH_BYTE();
    unsigned char srcVariableId = FETCH_BYTE();
    vm->variables[dstVariableId] += vm->variables[srcVariableId];
}

void op_addConst(Vm *vm)
{
    unsigned char variableId = FETCH_BYTE();
    int16_t value = FETCH_SHORT();
    vm->variables[variableId] += value;
}

void op_call(Vm *vm)
{
    unsigned short offset = FETCH_SHORT();
    vm->scriptStackCalls[vm->stackPtr] = vm->scriptPtr.ptr;
    if (vm->stackPtr == 0xFF)
    {
        //error("VirtualMachine::op_call() ec=0x%X stack overflow", 0x8F);
    }
    ++vm->stackPtr;
    vm->scriptPtr.ptr = offset;
}

void op_ret(Vm *vm)
{
    if (vm->stackPtr == 0)
    {
        //error("VirtualMachine::op_ret() ec=0x%X stack underflow", 0x8F);
    }
    --vm->stackPtr;
    vm->scriptPtr.ptr = vm->scriptStackCalls[vm->stackPtr];
}

void op_pauseThread(Vm *vm)
{
    vm->gotoNextThread = TRUE;
    //debug(DBG_VM, "VirtualMachine::op_pauseThread()");
    // gotoNextThread = true;
}

void op_jmp(Vm *vm)
{
    unsigned short pcOffset = FETCH_SHORT();
    vm->scriptPtr.ptr = pcOffset;
}

void op_setSetVect(Vm *vm)
{
    unsigned char threadId = FETCH_BYTE();
    unsigned short pcOffsetRequested = FETCH_SHORT();
    // printf("Setting thread %d to %d (in thread %d @ %d)\n", threadId, pcOffsetRequested,vm->currentThread,vm->scriptPtr.ptr);
    vm->threads[threadId].requestedThreadPtr = pcOffsetRequested;
    vm->threads[threadId].requestedIsActive = TRUE;
}

void op_jnz(Vm *vm)
{
    unsigned char i = FETCH_BYTE();
    --vm->variables[i];
    if (vm->variables[i] != 0)
    {
        op_jmp(vm);
    }
    else
    {
        FETCH_SHORT();
    }
}

void op_condJmp(Vm *vm)
{
    unsigned char opcode = FETCH_BYTE();
    unsigned char var = FETCH_BYTE();
    short b = vm->variables[var];
    short a;

    if (opcode & 0x80)
    {
        a = vm->variables[FETCH_BYTE()];
    } else if (opcode & 0x40)
    {
        a = FETCH_SHORT();
    } else
    {
        a = FETCH_BYTE();
    }

    unsigned char expr = FALSE;
    switch (opcode & 7)
    {
    case 0:
        expr = (b == a);
        if (Res_currentPartId() == GAME_PART1) {
            //
            // 0CB8: jmpIf(VAR(0x29) == VAR(0x1E), @0CD3)
            // ...
            //
            if (var == 0x29 && (opcode & 0x80) != 0) {
                // printf("Bypassing protection\n");
                // 4 symbols
                vm->variables[0x29] = vm->variables[0x1E];
                vm->variables[0x2A] = vm->variables[0x1F];
                vm->variables[0x2B] = vm->variables[0x20];
                vm->variables[0x2C] = vm->variables[0x21];
                // This skips the second code entry
                // vm->variables[0x31] = 1;
                // counters
                vm->variables[0x32] = 6;
                vm->variables[0x64] = 20;
                // warning("Script::op_condJmp() bypassing protection");
                expr = TRUE;
            }
        }
        break;
    case 1:
        expr = (b != a);
        break;
    case 2:
        expr = (b > a);
        break;
    case 3:
        expr = (b >= a);
        break;
    case 4:
        expr = (b < a);
        break;
    case 5:
        expr = (b <= a);
        break;
    default:
        break;
    }

    if (expr)
    {
        op_jmp(vm);
    }
    else
    {
        FETCH_SHORT();
    }
}

unsigned char requestedPalette = 0xff;
unsigned char currentPalette = 0xff;

void op_setPalette(Vm *vm)
{
    unsigned short paletteId = FETCH_SHORT();
    // printf("Settings Palette %d\n", paletteId);
    requestedPalette = paletteId>>8;
}

void op_resetThread(Vm *vm)
{
    unsigned char threadId = FETCH_BYTE();
    unsigned char i = FETCH_BYTE();

    i = i & (VM_NUM_THREADS - 1);
    char n = i - threadId;

    if (n < 0)
    {
        //warning("VirtualMachine::op_resetThread() ec=0x%X (n < 0)", 0x880);
        return;
    }
    ++n;
    unsigned char a = FETCH_BYTE();
    // printf("Settings thread states %d-%d (%d) to %d (in thread %d @ %d)\n", threadId, i, n, a, vm->currentThread,vm->scriptPtr.ptr);

    if (a==2)
    {
        while(n--)
        {
            vm->threads[threadId].requestedThreadPtr = 0xFFFE;
            ++threadId;
        }
    }
    else
    {
        while(n--)
        {
            vm->threads[threadId].requestedIsActive = 1-a;
            ++threadId;
        }
    }
}

void op_selectVideoPage(Vm *vm)
{
    unsigned char page = FETCH_BYTE();
    // TODO - Set video page
    Video_changePagePtr1(page);
    // beebScreen_SelectVideoPage(page);
}

void op_fillVideoPage(Vm *vm)
{
    unsigned char page = FETCH_BYTE();
    unsigned char color = FETCH_BYTE();
    // TODO - Fill video page
    Video_fillPage(page, color);
}

void op_copyVideoPage(Vm *vm)
{
    unsigned char srcPage = FETCH_BYTE();
    unsigned char dstPage = FETCH_BYTE();
    // TODO - Copy video page
    // printf("CopyPage %d to %d\n", srcPage, dstPage);
    Video_copyPage(srcPage, dstPage, vm->variables[VM_VARIABLE_SCROLL_Y]);
}



unsigned char egaPal[]={
        0x00, 0x00, 0x00, // black #0
        0x00, 0x00, 0xAA, // blue #1
        0x00, 0xAA, 0x00, // green #2
        0x00, 0xAA, 0xAA, // cyan #3
        0xAA, 0x00, 0x00, // red #4
        0xAA, 0x00, 0xAA, // magenta #5
        0xAA, 0x55, 0x00, // yellow, brown #20
        0xAA, 0xAA, 0xAA, // white, light gray #7
        0x55, 0x55, 0x55, // dark gray, bright black #56
        0x55, 0x55, 0xFF, // bright blue #57
        0x55, 0xFF, 0x55, // bright green #58
        0x55, 0xFF, 0xFF, // bright cyan #59
        0xFF, 0x55, 0x55, // bright red #60
        0xFF, 0x55, 0xFF, // bright magenta #61
        0xFF, 0xFF, 0x55, // bright yellow #62
        0xFF, 0xFF, 0xFF, // bright white #63
};

void sendPal(int palId)
{
    int pal[16];
    unsigned char *p = Res_segPalettes() + 32 * palId;
    if (ega_pal)
    {
        p+=1024;
        for(int i=0;i<16;++i)
        {
            int index = ((*p)>>4) * 3;
            p+=2;
            pal[i] = MAPRGB(egaPal[index]>>4,egaPal[index+1]>>4,egaPal[index+2]>>4);
        }
    }
    else
    {
        for(int i=0;i<16;++i)
        {
            uint8_t c1 = *(p + 0);
            uint8_t c2 = *(p + 1);
            unsigned char r = (((c1 & 0x0F) << 2) | ((c1 & 0x0F) >> 2)) << 2; // r
            unsigned char g = (((c2 & 0xF0) >> 2) | ((c2 & 0xF0) >> 6)) << 2; // g
            unsigned char b = (((c2 & 0x0F) >> 2) | ((c2 & 0x0F) << 2)) << 2; // b
            pal[i] = MAPRGB(r>>4,g>>4,b>>4);
            p+=2;
        }
    }
    beebScreen_SendPal(pal, 16);
}

int lastFrame = 0;
void op_blitFramebuffer(Vm *vm)
{
    unsigned char srcPage = FETCH_BYTE();
    // TODO - Handle Input
    // TODO - Update display
    // printf("Flipping page %d\n", srcPage);

    VM_inp_handleSpecialKeys(vm);

	vm->variables[0xF7] = 0;

    Video_updateDisplay(srcPage);

    beebScreen_SetBuffer(Video_getPage(0xfe), BS_BUFFER_FORMAT_8BPP, 320, 200);

    if (requestedPalette != 0xff)
    {
        sendPal(requestedPalette);        
        currentPalette = requestedPalette;
        requestedPalette = 0xff;
    }
    // Present the frame
    beebScreen_Flip();
    // Delay for however long is left
    int now = beebScreen_GetFrameCounter();
    if (now<lastFrame)
    {
        lastFrame-=256;
    }
    int timeToSleep = vm->variables[VM_VARIABLE_PAUSE_SLICES];
    int delay = (lastFrame + timeToSleep) - now;
    while(delay > 0)
    {
        beebScreen_VSync();
        delay--;
    }
    lastFrame = beebScreen_GetFrameCounter();
}

void op_killThread(Vm *vm)
{
    // printf("Kill thread %d @ %d\n", vm->currentThread, vm->scriptPtr.ptr);
    vm->scriptPtr.ptr = 0xFFFF;
    vm->gotoNextThread = TRUE;
}

void op_drawString(Vm *vm)
{
    unsigned short stringId = FETCH_SHORT();
    unsigned short x = FETCH_BYTE();
    unsigned short y = FETCH_BYTE();
    unsigned short color = FETCH_BYTE();
    Video_drawString(color, x, y, stringId);
    // TODO - Draw string
    // beebScreen_DrawString(stringId, x, y, color);
}

void op_sub(Vm *vm)
{
    unsigned char i = FETCH_BYTE();
    unsigned char j = FETCH_BYTE();
    vm->variables[i] -= vm->variables[j];
}

void op_and(Vm *vm)
{
    unsigned char i = FETCH_BYTE();
    short j = FETCH_SHORT();
    vm->variables[i] &= j;
}

void op_or(Vm *vm)
{
    unsigned char i = FETCH_BYTE();
    short j = FETCH_SHORT();
    vm->variables[i] |= j;
}

void op_shl(Vm *vm)
{
    unsigned char i = FETCH_BYTE();
    short j = FETCH_SHORT();
    vm->variables[i] <<= j;
}

void op_shr(Vm *vm)
{
    unsigned char i = FETCH_BYTE();
    short j = FETCH_SHORT();
    vm->variables[i] >>= j;
}

void op_playSound(Vm *vm)
{
    unsigned short resNum = FETCH_SHORT();
    unsigned char freq = FETCH_BYTE();
    unsigned char vol = FETCH_BYTE();
    unsigned char channel = FETCH_BYTE();
    // TODO - Play sound
    // beebScreen_PlaySound(resNum, freq, vol, channel);
}

void op_updateMemList(Vm *vm)
{
    unsigned short resourceId = FETCH_SHORT();
    // TODO - Update memory list
    if (resourceId == 0)
    {
        //player->stop();
        //mixer->stopAll();
        Res_invalidateRes();
    }
    else
    {
        Res_LoadPartsOrMemoryEntry(resourceId);
    }
}

void op_playMusic(Vm *vm)
{
    unsigned short resNum = FETCH_SHORT();
    unsigned short delay = FETCH_SHORT();
    unsigned char pos = FETCH_BYTE();
    // TODO - Play music
    // beebScreen_PlayMusic(resNum, delay, pos);
}


extern int demo;
extern int currentPartId;

void VM_initForPart(Vm *vm, unsigned short partId)
{
    //player->stop();
    //mixer->stopAll();

    // printf("Changing to part %d\n", partId);
    if (demo == TRUE)
    {
        partId = GAME_PART2;
        currentPartId = -1;
    }
    else if (partId == GAME_PART2)
    {
        demo &= 1;
    }

    vm->variables[0xE4] = 0x14;

    Res_SetupPart(partId);

    vm->scriptPtr.data = Res_segBytecode();

    for(int i=0;i< VM_NUM_THREADS; ++i)
    {
        vm->threads[i].isActive = TRUE;
        vm->threads[i].requestedIsActive = TRUE;
        vm->threads[i].requestedThreadPtr = 0xFFFF;
        vm->threads[i].threadPtr = 0xFFFF;
    }

    int firstThreadId = 0;
    vm->threads[firstThreadId].requestedThreadPtr = 0;
}

void VM_checkThreadRequests(Vm *vm)
{
    // TODO - Check thread requests
    if (Res_requestedNextPart() != 0)
    {
        // printf("Requesting next part %d\n", Res_requestedNextPart());
        VM_initForPart(vm, Res_requestedNextPart());
    }

    for(int threadId = 0; threadId < VM_NUM_THREADS; ++threadId)
    {
        vm->threads[threadId].isActive = vm->threads[threadId].requestedIsActive;
        
        unsigned short n = vm->threads[threadId].requestedThreadPtr;

        if (n != 0xFFFF)
        {
            vm->threads[threadId].threadPtr = (n == 0xFFFE) ? VM_INACTIVE_THREAD : n;
            vm->threads[threadId].requestedThreadPtr = 0xFFFF;
        }
    }
}

#define COLOR_BLACK 0xFF
#define DEFAULT_ZOOM 0x40

void VM_executeThread(Vm *vm) 
{
    // printf("Executing thread %d @ %d\n", vm->currentThread, vm->scriptPtr.ptr);
    while(!vm->gotoNextThread)
    {
        unsigned char opcode = FETCH_BYTE();
        if (opcode & 0x80)
        {
			unsigned short off = (((opcode &0x7f) << 8) | FETCH_BYTE()) * 2;

            // printf("Displaying cinematic @ %04x\n",off);

			int16_t x = FETCH_BYTE();
			int16_t y = FETCH_BYTE();
			int16_t h = y - 199;
			if (h > 0) {
				y = 199;
				x += h;
			}
			// debug(DBG_VIDEO, "vid_opcd_0x80 : opcode=0x%X off=0x%X x=%d y=%d", opcode, off, x, y);

			// This switch the polygon database to "cinematic" and probably draws a black polygon
			// over all the screen.
			Video_SetDataPtr(Res_segCinematic(), off);
            Point pt;
            pt.x=x;
            pt.y=y;
			Video_readAndDrawPolygon(COLOR_BLACK, DEFAULT_ZOOM, pt);

			continue;

        }
        else if (opcode & 0x40)
        {
			short x, y;
            int useSeg2 = FALSE;
			unsigned short off = FETCH_SHORT() * 2;

            // printf("Displaying sprite @ %04x\n",off);

			x = FETCH_BYTE();

			if (!(opcode & 0x20)) 
			{
				if (!(opcode & 0x10))  // 0001 0000 is set
				{
					x = (x << 8) | FETCH_BYTE();
				} else {
					x = vm->variables[x];
				}
			} 
			else 
			{
				if (opcode & 0x10) { // 0001 0000 is set
					x += 0x100;
				}
			}

			y = FETCH_BYTE();

			if (!(opcode & 8))  // 0000 1000 is set
			{
				if (!(opcode & 4)) { // 0000 0100 is set
					y = (y << 8) | FETCH_BYTE();
				} else {
					y = vm->variables[y];
				}
			}

			uint16_t zoom = FETCH_BYTE();

			if (!(opcode & 2))  // 0000 0010 is set
			{
				if (!(opcode & 1)) // 0000 0001 is set
				{
					--vm->scriptPtr.ptr;
					zoom = 0x40;
				} 
				else 
				{
					zoom = vm->variables[zoom];
				}
			} 
			else 
			{
				
				if (opcode & 1) { // 0000 0001 is set
				    useSeg2 = TRUE;
					--vm->scriptPtr.ptr;
					zoom = 0x40;
				}
			}
			// debug(DBG_VIDEO, "vid_opcd_0x40 : off=0x%X x=%d y=%d", off, x, y);
			Video_SetDataPtr(useSeg2 ? Res_segVideo2() : Res_segCinematic(), off);
            Point pt;
            pt.x=x;
            pt.y=y;
			Video_readAndDrawPolygon(0xFF, zoom, pt);

			continue;

        }
        else if (opcode <= 0x1a)
        {
            // printf("Executing opcode: %d @ %04d\n", opcode, vm->scriptPtr.ptr);
            opCodes[opcode](vm);
        }
        else
        {
            printf("Unknown opcode: %d @ %04x\n", opcode, vm->scriptPtr.ptr);
            exit(1);
            //error("VirtualMachine::executeThread() ec=0x%X (opcode > 0x1A)", 0x8F);
        }
    }
}

void VM_hostFrame(Vm *vm)
{
    for(int threadId = 0; threadId < VM_NUM_THREADS; ++threadId)
    {
        if (!vm->threads[threadId].isActive)
        {
            continue;
        }

        unsigned short n = vm->threads[threadId].threadPtr;

        if (n != VM_INACTIVE_THREAD)
        {
            vm->scriptPtr.ptr = n;
            vm->stackPtr = 0;
            vm->gotoNextThread = FALSE;
            vm->currentThread = threadId;
            VM_executeThread(vm);

            vm->threads[threadId].threadPtr = vm->scriptPtr.ptr;

        }
    }
}

void VM_inp_updatePlayer(Vm *vm)
{
    Sys_processEvents();
	// sys->processEvents();

	// if (Res_currentPartId() == 0x3E89) {
	// 	char c = sys->input.lastChar;
	// 	if (c == 8 || /*c == 0xD |*/ c == 0 || (c >= 'a' && c <= 'z')) {
	// 		vm->variables[VM_VARIABLE_LAST_KEYCHAR] = c & ~0x20;
	// 		sys->input.lastChar = 0;
	// 	}
	// }

	int16_t lr = 0;
	int16_t m = 0;
	int16_t ud = 0;

	if (Sys_input.buttonMap & PlayerInput_DIR_RIGHT) {
		lr = 1;
		m |= 1;
	}
	if (Sys_input.buttonMap & PlayerInput_DIR_LEFT) {
		lr = -1;
		m |= 2;
	}
	if (Sys_input.buttonMap & PlayerInput_DIR_DOWN) {
		ud = 1;
		m |= 4;
	}

	vm->variables[VM_VARIABLE_HERO_POS_UP_DOWN] = ud;

	if (Sys_input.buttonMap & PlayerInput_DIR_UP) {
		vm->variables[VM_VARIABLE_HERO_POS_UP_DOWN] = -1;
	}

	if (Sys_input.buttonMap & PlayerInput_DIR_UP) { // inpJump
		ud = -1;
		m |= 8;
	}

	vm->variables[VM_VARIABLE_HERO_POS_JUMP_DOWN] = ud;
	vm->variables[VM_VARIABLE_HERO_POS_LEFT_RIGHT] = lr;
	vm->variables[VM_VARIABLE_HERO_POS_MASK] = m;
	int16_t button = 0;

	if (Sys_input.buttonMap & PlayerInput_FIRE) { // inpButton
		button = 1;
		m |= 0x80;
	}

	vm->variables[VM_VARIABLE_HERO_ACTION] = button;
	vm->variables[VM_VARIABLE_HERO_ACTION_POS_MASK] = m;
}

extern int amiga;

void VM_inp_handleSpecialKeys(Vm *vm) {

	if (Sys_input.buttonMap & PlayerInput_ESCAPE) {

		if (Res_currentPartId() != GAME_PART1 && Res_currentPartId() != GAME_PART2) 
        {			
            Sys_input.buttonMap &= ~PlayerInput_ESCAPE;
			while (!Sys_input.buttonMap & PlayerInput_ESCAPE) {
				Sys_sleep(200);
				Sys_processEvents();
			}
		}
	}

	if (Sys_input.buttonMap & PlayerInput_CODE) {
		if (Res_currentPartId() != GAME_PART_LAST && Res_currentPartId() != GAME_PART_FIRST) {
			Res_setRequestedNextPart(GAME_PART_LAST);
		}
	}

    if (Sys_input.buttonMap & PlayerInput_F0 && !amiga) 
    {
        requestedPalette = currentPalette;
        ega_pal = !ega_pal;
    }

	// XXX
	if (vm->variables[0xC9] == 1) {
		// warning("VirtualMachine::inp_handleSpecialKeys() unhandled case (vmVariables[0xC9] == 1)");
	}

}

#define GET_BYTE() (ptr->data[ptr->ptr++])
#define GET_SHORT() ((ptr->data[ptr->ptr++] << 8) | (ptr->data[ptr->ptr++]))

unsigned char addrUsed[0x10000];
const char *varNames[256];

const char *printVar(int var,int index)
{
    static char buffer[4][64];

    if (varNames[var])
    {
        sprintf(buffer[index],"VAR(%s)",varNames[var]);
    }
    else
    {
        sprintf(buffer[index],"VAR(%02x)",var);
    }
    return buffer[index];
}

const char *printAddr(int addr)
{
    static char buffer[64];
    if (addrUsed[addr] == 0)
    {
        sprintf(buffer,"@%04x",addr);
    }
    else if (addrUsed[addr] == 1)
    {
        sprintf(buffer,"@%04x",addr);
    }
    else
    {
        sprintf(buffer,"@%04x_%d",addr,addrUsed[addr] & 127);
    }
    return buffer;
}

const char *printString(int stringId)
{
    StrEntry *entry = Video_stringsTableEng;
    while(entry->id != END_OF_STRING_DICTIONARY)
    {
        if (entry->id == stringId)
        {
            return entry->str;
        }
        entry++;
    }
    return "<not found>";
}

void dis_movConst(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned char variableId = GET_BYTE();
    int16_t value = GET_SHORT();
    if (pass == 1)
        printf("%04x:     mov %s, #%d\n",addr, printVar(variableId,0), value);

}

void dis_mov(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned char dstVariableId = GET_BYTE();
    unsigned char srcVariableId = GET_BYTE();
    if (pass == 1)
        printf("%04x:     mov %s, %s\n",addr, printVar(dstVariableId,0), printVar(srcVariableId,1));
}

void dis_add(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned char dstVariableId = GET_BYTE();
    unsigned char srcVariableId = GET_BYTE();
    if (pass == 1)
        printf("%04x:     add %s, %s\n",addr, printVar(dstVariableId,0), printVar(srcVariableId,1));
}

void dis_addConst(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned char variableId = GET_BYTE();
    int16_t value = GET_SHORT();
    if (pass == 1)
        printf("%04x:     add %s, #%d\n",addr, printVar(variableId,0), value);
}

void dis_call(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned short offset = GET_SHORT();
    if (pass == 0)
        addrUsed[offset] = 1;
    else
        printf("%04x:     call %s\n",addr, printAddr(offset));
}
void dis_ret(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    if (pass == 1)
        printf("%04x:     ret\n",addr);
}

void dis_pauseThread(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    if (pass == 1)
        printf("%04x:     pauseThread\n",addr);
}
void dis_jmp(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned short pcOffset = GET_SHORT();
    if (pass == 0)
        addrUsed[pcOffset] = 1;
    else
        printf("%04x:     jmp %s\n",addr, printAddr(pcOffset));
}
void dis_setSetVect(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned char threadId = GET_BYTE();
    unsigned short pcOffsetRequested = GET_SHORT();
    if (pass == 0)
        addrUsed[pcOffsetRequested] = 128+threadId;
    else
        printf("%04x:     setSetVect %d, %s\n",addr, threadId, printAddr(pcOffsetRequested));
}

void dis_jnz(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned char i = GET_BYTE();
    uint16_t pcOffset = GET_SHORT();
    if (pass == 0)
        addrUsed[pcOffset] = 1;
    else
        printf("%04x:     jnz %s, %s\n",addr, printVar(i,0), printAddr(pcOffset));
}

const char *condJmpNames[] = {
    "==",
    "!=",
    ">",
    ">=",
    "<",
    "<="
};

void dis_condJmp(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned char opcode = GET_BYTE();
    unsigned char var = GET_BYTE();
    short a;
    int var2 = FALSE;

    if (opcode & 0x80)
    {
        a = GET_BYTE();
        var2 = TRUE;
    } 
    else if (opcode & 0x40)
    {
        a = GET_SHORT();
    } else
    {
        a = GET_BYTE();
    }

    unsigned short pcOffset = GET_SHORT();

    if (pass == 0)
    {
        addrUsed[pcOffset] = 1;
    }
    else
    {
        if (var2)
        {
            printf("%04x:     jmpCond %s %s %s, %s\n",addr, printVar(var,0), condJmpNames[opcode&7], printVar(a,1), printAddr(pcOffset));

        }
        else
        {
            printf("%04x:     jmpCond %s %s %d, %s\n",addr, printVar(var,0), condJmpNames[opcode&7], a, printAddr(pcOffset));
        }
    }
}

void dis_setPalette(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned short paletteId = GET_SHORT();
    if (pass == 1)
        printf("%04x:     setPalette %d\n",addr, paletteId>>8);
}

void dis_resetThread(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned char threadId = GET_BYTE();
    unsigned char i = GET_BYTE();
    unsigned char a = GET_BYTE();
    if (pass == 1)
        printf("%04x:     resetThread %d, %d, %d\n",addr, threadId, i, a);
}

void dis_selectVideoPage(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned char page = GET_BYTE();
    if (pass == 1)
        printf("%04x:     selectVideoPage %d\n",addr, page);
}

void dis_fillVideoPage(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned char page = GET_BYTE();
    unsigned char color = GET_BYTE();
    if (pass == 1)
        printf("%04x:     fillVideoPage %d, %d\n",addr, page, color);
}

void dis_copyVideoPage(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned char srcPage = GET_BYTE();
    unsigned char dstPage = GET_BYTE();
    if (pass == 1)
        printf("%04x:     copyVideoPage %d, %d\n",addr, srcPage, dstPage);
}

void dis_blitFramebuffer(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned char srcPage = GET_BYTE();
    if (pass == 1)
        printf("%04x:     blitFramebuffer %d\n",addr, srcPage);
}

void dis_killThread(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    if (pass == 1)
        printf("%04x:     killThread\n",addr);
}

void dis_drawString(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned short stringId = GET_SHORT();
    unsigned short x = GET_BYTE();
    unsigned short y = GET_BYTE();
    unsigned short color = GET_BYTE();
    if (pass == 1)
        printf("%04x:     drawString $%d, %d, %d, %d  ---  \"%s\"\n",addr, stringId, x, y, color, printString(stringId));
}

void dis_sub(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned char i = GET_BYTE();
    unsigned char j = GET_BYTE();
    if (pass == 1)
        printf("%04x:     sub %s, %s\n",addr, printVar(i,0), printVar(j,1));
}
void dis_and(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned char i = GET_BYTE();
    short j = GET_SHORT();
    if (pass == 1)
        printf("%04x:     and %s, #%d\n",addr, printVar(i,0), j);
}
void dis_or(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned char i = GET_BYTE();
    short j = GET_SHORT();
    if (pass == 1)
        printf("%04x:     or %s, #%d\n",addr, printVar(i,0), j);
}
void dis_shl(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned char i = GET_BYTE();
    short j = GET_SHORT();
    if (pass == 1)
        printf("%04x:     shl %s, #%d\n",addr, printVar(i,0), j);
}
void dis_shr(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned char i = GET_BYTE();
    short j = GET_SHORT();
    if (pass == 1)
        printf("%04x:     shr %s, #%d\n",addr, printVar(i,0), j);
}
void dis_playSound(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned short resNum = GET_SHORT();
    unsigned char freq = GET_BYTE();
    unsigned char vol = GET_BYTE();
    unsigned char channel = GET_BYTE();
    if (pass == 1)
        printf("%04x:     playSound %d, %d, %d, %d\n",addr, resNum, freq, vol, channel);
}

void dis_updateMemList(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned short resourceId = GET_SHORT();
    if (pass == 1)
        printf("%04x:     updateMemList %d\n",addr, resourceId);
}
void dis_playMusic(VmPtr *ptr,int pass)
{
    int addr = ptr->ptr-1;
    unsigned short resNum = GET_SHORT();
    unsigned short delay = GET_SHORT();
    unsigned char pos = GET_BYTE();
    if (pass == 1)
        printf("%04x:     playMusic %d, %d, %d\n",addr, resNum, delay, pos);
}

void disassemble(Vm *vm)
{
    VmPtr rawPtr;
    VmPtr *ptr = &rawPtr;

    memset(addrUsed, 0, sizeof(addrUsed));
    memset(varNames, 0, sizeof(varNames));
    varNames[VM_VARIABLE_RANDOM_SEED         ] = "RANDOM_SEED";
    varNames[VM_VARIABLE_LAST_KEYCHAR        ] = "LAST_KEYCHAR";
    varNames[VM_VARIABLE_HERO_POS_UP_DOWN    ] = "HERO_POS_UP_DOWN";
    varNames[VM_VARIABLE_MUS_MARK            ] = "MUS_MARK";
    varNames[VM_VARIABLE_SCROLL_Y            ] = "SCROLL_Y";
    varNames[VM_VARIABLE_HERO_ACTION         ] = "HERO_ACTION";
    varNames[VM_VARIABLE_HERO_POS_JUMP_DOWN  ] = "HERO_POS_JUMP_DOWN";
    varNames[VM_VARIABLE_HERO_POS_LEFT_RIGHT ] = "HERO_POS_LEFT_RIGHT";
    varNames[VM_VARIABLE_HERO_POS_MASK       ] = "HERO_POS_MASK";
    varNames[VM_VARIABLE_HERO_ACTION_POS_MASK] = "HERO_ACTION_POS_MASK";
    varNames[VM_VARIABLE_PAUSE_SLICES        ] = "PAUSE_SLICES";     
    varNames[0x1e] = "PROTECTION_SYMBOL_1";   
    varNames[0x1f] = "PROTECTION_SYMBOL_2";   
    varNames[0x20] = "PROTECTION_SYMBOL_3";   
    varNames[0x21] = "PROTECTION_SYMBOL_4"; 
    varNames[0x29] = "PROTECTION_CHECK_1";
    varNames[0x2A] = "PROTECTION_CHECK_2";
    varNames[0x2B] = "PROTECTION_CHECK_3";
    varNames[0x2C] = "PROTECTION_CHECK_4";
    varNames[0x32] = "PROTECTION_COUNTER";
    varNames[0x64] = "PROTECTION_COUNTER2";
    varNames[0x54] = "GAME_VERSION";

    printf("Disassembling\n");

    for(int pass = 0;pass < 2; ++pass)
    {
        ptr->data = vm->scriptPtr.data;
        ptr->ptr = 0;
        
        uint16_t byteCodeSize = Res_sizeBytecode();

        printf("Pass %d\n",pass);

        while(ptr->ptr < byteCodeSize)
        {
            unsigned short addr = ptr->ptr;
            unsigned char opcode = GET_BYTE();
            if (addrUsed[addr] && pass == 1)
            {
                if(addrUsed[addr]>127)
                {
                    printf("%04x: @%04x_%d:\n",addr,addr,addrUsed[addr]&127);
                }
                else
                {
                    printf("%04x: @%04x:\n",addr,addr);
                }
            }
            if (opcode & 0x80)
            {
                int data = ((opcode &0x7f <<8) |GET_BYTE())<<1;
                unsigned char x = GET_BYTE();
                unsigned char y = GET_BYTE();
            	int16_t h = y - 199;
                if (h > 0) {
                    y = 199;
                    x += h;
                }
                if (pass == 1)
                {
                    printf("%04x:     Cinematic @%x, %d, %d\n",addr,data,x,y);
                }
            }
            else if (opcode & 0x40)
            {
                unsigned short off = (GET_SHORT()) << 1;
                int varx = (opcode & 0x30) == 0x10;
                int vary = (opcode & 0x0c) == 0x04;
                int varz = (opcode & 3) == 0x01;
                int seg2 = (opcode & 3) == 0x02;

                short x = GET_BYTE();

                if (!(opcode & 0x20)) 
                {
                    if (!(opcode & 0x10))  // 0001 0000 is set
                    {
                        x = (x << 8) | GET_BYTE();
                    }
                } 
                else 
                {
                    if (opcode & 0x10) { // 0001 0000 is set
                        x += 0x100;
                    }
                }

                short y = GET_BYTE();

                if (!(opcode & 8))  // 0000 1000 is set
                {
                    if (!(opcode & 4)) { // 0000 0100 is set
                        y = (y << 8) | GET_BYTE();
                    } 
                }

                uint16_t zoom = 0x40;

                if (!(opcode & 2))
                {
                    if (opcode & 1) {
                        zoom = GET_BYTE();
                    }
                }
                else if (!(opcode & 1))
                {
                    zoom = GET_BYTE();
                }
                if (pass == 1)
                {
                    printf("%04x:     Sprite @%x",addr,off);
                    if (varx)
                    {
                        printf(", %s",printVar(x,0));
                    }
                    else
                    {
                        printf(", %d",x);
                    }
                    if (vary)
                    {
                        printf(", %s",printVar(y,1));
                    }
                    else
                    {
                        printf(", %d",y);
                    }
                    if (varz)
                    {
                        printf(", %s",printVar(zoom,2));
                    }
                    else
                    {
                        printf(", %d",zoom);
                    }
                    printf(", %d\n",seg2);
                }

            }
            else if (opcode <= 0x1a)
            {
                disCodes[opcode](ptr,pass);
            }
            else
            {
                if (pass == 1)
                {
                    printf("%04x:     Unknown opcode: %d\n",addr, opcode);
                }
            }
        }
    }
}