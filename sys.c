#include "beebScreen/beebScreen.h"
#include "sys.h"
#include "bbckeycodes.h"

// Keys for each button press
unsigned char keyMap[]={
#ifdef WINDOWS
    BBC_CURU,
    BBC_CURD,
    BBC_CURL,
    BBC_CURR,
    BBC_SPACE,
#else
    BBC_COLON,
    BBC_SLASH,
    BBC_z,
    BBC_x,
    BBC_RETURN,
#endif
    BBC_ESC,
    BBC_c,
    BBC_f0
};

extern int demo;

Input Sys_input={0,0};

void Sys_processEvents()
{
    Sys_input.buttonMap=0;
    for(int i=0;i<8;++i)
    {
        if (beebScreen_ScanKey(keyMap[i]))
        {
            Sys_input.buttonMap|=(1<<i);
            demo |= 2;
        }
    }
}

void Sys_sleep(int ms)
{
    while(ms>=20)
    {
        beebScreen_VSync();
        ms-=20;
    }
}