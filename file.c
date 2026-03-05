#include "beebScreen/beebScreen.h"
#include "file.h"

FileEntry fileEntries[]={
    {"BANK01", NULL, 0},
    {"BANK02", NULL, 0},
    {"BANK03", NULL, 0},
    {"BANK04", NULL, 0},
    {"BANK05", NULL, 0},
    {"BANK06", NULL, 0},
    {"BANK07", NULL, 0},
    {"BANK08", NULL, 0},
    {"BANK09", NULL, 0},
    {"BANK0A", NULL, 0},
    {"BANK0B", NULL, 0},
    {"BANK0C", NULL, 0},
    {"BANK0D", NULL, 0}
};

char dataPath[256];
File fileHandles[16];

void File_Init(const char *path)
{
    strncpy(dataPath,path,sizeof(dataPath));
    for(int i=0;i<16;++i)
    {
        fileHandles[i].data=NULL;
    }
}

void File_Cache(FileEntry *entry)
{
    char filename[256];
    #ifdef WINDOWS
    snprintf(filename,sizeof(filename),"%s/%s",dataPath,entry->filename);
    #else
    snprintf(filename,sizeof(filename),"%s.%s",dataPath,entry->filename);
    #endif
    FILE *f=fopen(filename,"rb");
    if(f)
    {
        fseek(f,0,SEEK_END);
        entry->size=ftell(f);
        fseek(f,0,SEEK_SET);
        entry->data=malloc(entry->size);
        fread(entry->data,1,entry->size,f);
        fclose(f);
    }
    else
    {
        entry->size=0;
        entry->data=NULL;
    }
}

File *File_GetHandle(FileEntry *entry)
{
    for(int i=0;i<16;++i)
    {
        if(fileHandles[i].data==NULL)
        {
            fileHandles[i].data=entry->data;
            fileHandles[i].size=entry->size;
            fileHandles[i].pos=0;
            return &fileHandles[i];
        }
    }
    return NULL;
}

File *File_Open(const char *filename)
{
    for(int i=0;i<sizeof(fileEntries)/sizeof(FileEntry);++i)
    {
        if(strcmp(fileEntries[i].filename,filename)==0)
        {
            if (fileEntries[i].data==NULL)
            {
                File_Cache(&fileEntries[i]);
            }
            return File_GetHandle(&fileEntries[i]);
        }
    }
    return NULL;
}

void File_Read(File *file,unsigned char *buffer,int size)
{
    if(file->pos+size>file->size)
    {
        size=file->size-file->pos;
    }
    memcpy(buffer,file->data+file->pos,size);
    file->pos+=size;
}

void File_Seek(File *file,int offset,int whence)
{
    switch(whence)
    {
        case SEEK_SET:
            file->pos=offset;
            break;

        case SEEK_CUR:
            file->pos+=offset;
            break;

        case SEEK_END:
            file->pos=file->size+offset;
            break;
    }
    if (file->pos<0)
    {
        file->pos=0;
    }
    else if (file->pos>file->size)
    {
        file->pos=file->size;
    }
}

void File_Close(File *file)
{
    file->data=NULL;
}