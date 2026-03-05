#ifndef _FILE_H
#define _FILE_H

typedef struct File {
    unsigned char *data;
    int size;
    int pos;
} File;

typedef struct FileEntry {
    const char *filename;
    const unsigned char *data;
    int size;
} FileEntry;

void File_Init(const char *path);
File *File_Open(const char *filename);
void File_Read(File *file,unsigned char *buffer,int size);
void File_Seek(File *file,int offset,int whence);
void File_Close(File *file);

#endif