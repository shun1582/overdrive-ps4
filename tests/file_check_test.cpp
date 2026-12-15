#include "../src/file_check.h"
#include <assert.h>
#include <stdio.h>
struct FakeIO {
 int opens=0,closes=0,pos=0;int openCode=7,closeCode=0;int64_t length=358088704,seekCode=0,readCode=13;
 unsigned char bytes[112]={0x7f,'C','N','T'};
 FakeIO(){memcpy(bytes+0x47,"CUSA06840",9);}
 int open(const char*){++opens;return openCode;}
 int64_t seek(int,int64_t,int whence){return whence==2?length:seekCode;}
 int64_t read(int,void* out,size_t size){if(readCode<=0)return readCode;size_t n=(size_t)readCode;if(n>size)n=size;memcpy(out,bytes+pos,n);pos+=(int)n;return (int64_t)n;}
 int close(int){++closes;return closeCode;}
};
static FileCheck run(FakeIO& io,uint64_t size=358088704){return checkPackageFile(io,"dummy",size,"CUSA06840");}
int main(){
 FakeIO good;assert(run(good).stage==FILE_OK && good.closes==1 && good.pos==112);
 FakeIO large;large.length=8589934593LL;assert(run(large,8589934593ULL).stage==FILE_OK);
 FakeIO shortFile;shortFile.length--;assert(run(shortFile).stage==FILE_SIZE && shortFile.closes==1);
 FakeIO longFile;longFile.length++;assert(run(longFile).stage==FILE_SIZE);
 FakeIO open;open.openCode=-1;assert(run(open).stage==FILE_OPEN && open.closes==0);
 FakeIO length;length.length=-1;assert(run(length).stage==FILE_LENGTH && length.closes==1);
 FakeIO seek;seek.seekCode=-1;assert(run(seek).stage==FILE_SEEK && seek.closes==1);
 FakeIO read;read.readCode=-1;assert(run(read).stage==FILE_READ && read.closes==1);
 FakeIO eof;eof.readCode=0;assert(run(eof).stage==FILE_READ);
 FakeIO bad;bad.bytes[0]='<';assert(run(bad).stage==FILE_HEADER);
 FakeIO title;title.bytes[0x47]='X';assert(run(title).stage==FILE_HEADER);
 FakeIO close;close.closeCode=-1;assert(run(close).stage==FILE_CLOSE);
 puts("File checks passed: exact 64-bit length, partial reads, header/title checks, I/O failures and descriptor cleanup.");
}
