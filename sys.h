#ifndef _SYS_H
#define _SYS_H

#define PlayerInput_DIR_UP 1
#define PlayerInput_DIR_DOWN 2
#define PlayerInput_DIR_LEFT 4
#define PlayerInput_DIR_RIGHT 8
#define PlayerInput_FIRE 16
#define PlayerInput_ESCAPE 32
#define PlayerInput_CODE 64
#define PlayerInput_F0 128

typedef struct Input {
    int buttonMap;
    int lastKey;
} Input;

extern Input Sys_input;

void Sys_processEvents();
void Sys_sleep(int ms);

#endif