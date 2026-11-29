#include "kernel.h"
#include "kernel_file_flush.h"
#include <stdio.h>
#include <stdlib.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"line %u: %s\n",__LINE__,#x);exit(1);}}while(0)
int main(void)
{
    XBOX_IO_STATUS_BLOCK ios;ios.Status=0;ios.Information=123;
    CHECK(xbox_flush_file_checked(INVALID_HANDLE_VALUE,&ios)==STATUS_INVALID_HANDLE);
    CHECK(ios.Status==STATUS_INVALID_HANDLE&&ios.Information==0);
    CHECK(xbox_flush_file_checked(INVALID_HANDLE_VALUE,NULL)==STATUS_INVALID_PARAMETER);
    char root[MAX_PATH],name[MAX_PATH];CHECK(GetTempPathA(MAX_PATH,root)>0);
    CHECK(GetTempFileNameA(root,"taf",0,name)!=0);
    HANDLE f=CreateFileA(name,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_TEMPORARY|FILE_FLAG_DELETE_ON_CLOSE,NULL);
    CHECK(f!=INVALID_HANDLE_VALUE);
    const char data[]="synthetic ThirdAge save flush fixture";DWORD written;
    CHECK(WriteFile(f,data,sizeof(data),&written,NULL)&&written==sizeof(data));
    CHECK(xbox_flush_file_checked(f,&ios)==STATUS_SUCCESS);
    CHECK(ios.Status==STATUS_SUCCESS&&ios.Information==0);
    HANDLE read_only=CreateFileA(name,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,NULL,OPEN_EXISTING,0,NULL);
    CHECK(read_only!=INVALID_HANDLE_VALUE);
    CHECK(xbox_flush_file_checked(read_only,&ios)==STATUS_UNSUCCESSFUL);
    CHECK(ios.Status==STATUS_UNSUCCESSFUL&&ios.Information==0);
    CHECK(CloseHandle(read_only));
    CHECK(SetFilePointer(f,0,NULL,FILE_BEGIN)==0);
    char actual[sizeof(data)];DWORD got;
    CHECK(ReadFile(f,actual,sizeof(actual),&got,NULL)&&got==sizeof(actual));
    CHECK(!memcmp(actual,data,sizeof(data)));CHECK(CloseHandle(f));
    CHECK(GetFileAttributesA(name)==INVALID_FILE_ATTRIBUTES);
    printf("Save flush adapter: %u checks (not gameplay save/load)\n",checks);return 0;
}
