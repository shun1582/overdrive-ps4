#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
extern "C" unsigned char* stbi_load_from_memory(const unsigned char*,int,int*,int*,int*,int);
extern "C" int stbi_info_from_memory(const unsigned char*,int,int*,int*,int*);
extern "C" void stbi_image_free(void*);
int main(int argc,char** argv){
 assert(argc==2);FILE* f=fopen(argv[1],"rb");assert(f);fseek(f,0,SEEK_END);long size=ftell(f);rewind(f);
 auto* data=(unsigned char*)malloc(size);assert(data);assert(fread(data,1,size,f)==(size_t)size);fclose(f);
 int w=0,h=0,n=0;assert(stbi_info_from_memory(data,(int)size,&w,&h,&n));assert(w>0 && h>0);
 unsigned char* pixels=stbi_load_from_memory(data,(int)size,&w,&h,&n,4);assert(pixels);stbi_image_free(pixels);
 assert(!stbi_load_from_memory(data,4,&w,&h,&n,4));
 const unsigned char html[]="<html>not a cover</html>";assert(!stbi_load_from_memory(html,sizeof(html),&w,&h,&n,4));
 free(data);puts("Real catalog cover decoded; truncated image and HTML rejected.");
}
