#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "beebScreen/beebScreen.h"
#include "resource.h"
#include "file.h"
#include "video.h"
#include "vm.h"
#include "data.h"

int pal[] = {
    MAPRGB(0,0,0),
    MAPRGB(0,0,8),
    MAPRGB(8,0,0),
    MAPRGB(0,8,8),
    MAPRGB(0,8,0),
    MAPRGB(0,8,8),
    MAPRGB(8,8,0),
    MAPRGB(8,8,8),
    MAPRGB(0,0,0),
    MAPRGB(0,0,15),
    MAPRGB(15,0,0),
    MAPRGB(15,0,15),
    MAPRGB(0,15,0),
    MAPRGB(0,15,15),
    MAPRGB(15,15,0),
    MAPRGB(15,15,15),
};

void printUsage()
{
    printf("Another World BBC Micro\n");
    printf("Usage: AW -? -h -n -e -c -p <part> -d <part>\n");
    printf("Options:\n");
    printf("  -?        Show this help\n");
    printf("  -h        Use RGB2HDMI mode\n");
    printf("  -n        Use NULA mode\n");
    printf("  -e        Use EGA palette\n");
    printf("  -a        Use Amiga data\n");
    printf("  -c        Cache resource banks\n");
    printf("  -p <part> Start at part <part>\n");
    printf("  -d <part> Disassemble part <part>\n");
    printf("  -i        Run looping introduction\n");
}

int amiga = FALSE;
int demo = FALSE;

int main(int argc,char *argv[])
{
    int hdmi = FALSE;
    int nula = FALSE;
    int cache = FALSE;
    int disass = FALSE;
    int dispart = 0;
    int startpart = 1;
    int ega = FALSE;

    for(int i=1;i<argc;i++)
    {
        if (argv[i][0]=='-')
        {
            switch(argv[i][1])
            {
                case '?':
                    printUsage();
                    return 0;
                case 'h':
                case 'H':
                    hdmi = TRUE;
                    break;
                case 'n':
                case 'N':
                    nula = TRUE;
                    break;
                case 'c':
                case 'C':
                    cache = TRUE;
                    break;
                case 'd':
                case 'D':
                    disass = TRUE;
                    dispart = atoi(argv[++i]);
                    break;
                case 'p':
                case 'P':
                    startpart = atoi(argv[++i]);
                    break;
                case 'e':
                case 'E':
                    ega = TRUE;
                    break;
                case 'a':
                case 'A':
                    amiga = TRUE;
                    break;
                case 'i':
                case 'I':
                    demo = TRUE;
                    break;
                default:
                    printf("Unknown option %s\n",argv[i]);
                    return 1;
            }
        }
        else
        {
            printUsage();
            return 1;
        }
    }
    printf("Another World\n");
    printf("By Eric Chahi\n");
    printf("Ported to the BBC Micro by James Watson\n");
    printf("Version 0.1\n\n");


    if (amiga)
    {
        Res_UseAmigaData();
        File_Init("amiga");
        printf("Amiga Version\n");
    }
    else
    {
        File_Init("data");
        Res_LoadMemList("data.memlist");
        printf("DOS Version\n");
    }
    Res_Init(cache);

    // TODO: Move to Video_Init
    Video_Init(nula, hdmi, ega);

    Vm vm;

    VM_Init(&vm);

    if (disass)
    {
        VM_initForPart(&vm, GAME_PART1 + dispart - 1);
        disassemble(&vm);
        return 0;
    }

    unsigned int part = GAME_PART1 + startpart - 1;

    VM_initForPart(&vm, part);

    // Remove me when we have proper code running 
    beebScreen_SendPal(pal,16);

    while(TRUE)
    {
        VM_checkThreadRequests(&vm);

        VM_inp_updatePlayer(&vm);

        VM_hostFrame(&vm);
    }

    beebScreen_Flip();

    beebScreen_WaitForKey();
    beebScreen_Quit();
}