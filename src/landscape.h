#pragma once
#include "app.h"

// Center-crop once on the worker thread. Sample between pixels for small sources.
static void landscape(uint32_t* out,const unsigned char* image,int w,int h,int anchor=50){
    constexpr int width=App::bannerW,height=App::bannerH;
    int sw=w,sh=h;
    if((int64_t)w*height>h*width)sw=h*width/height;
    else sh=w*height/width;
    // Shift the crop window within the available overscan. Never deform
    // the image to fit between the text and the featured list.
    int left=(w-sw)*anchor/100;
    for(int y=0;y<height;++y){
        int v=(h-sh)/2*256+(int64_t)y*(sh-1)*256/(height-1);
        int y0=v/256,y1=y0+1<h?y0+1:y0;
        int fy=v%256;
        for(int x=0;x<width;++x){
            int u=left*256+(int64_t)x*(sw-1)*256/(width-1);
            int x0=u/256,x1=x0+1<w?x0+1:x0;
            int fx=u%256;
            int t=x>500?255:x*255/500;
            int light=t*t*(765-2*t)/65025;
            if(y>height/2)light=light*(height+height/2-y)/height;
            uint32_t pixel=0xff000000;
            for(int c=0;c<3;++c){
                int top=image[4*(y0*w+x0)+c]*(256-fx)+image[4*(y0*w+x1)+c]*fx;
                int bottom=image[4*(y1*w+x0)+c]*(256-fx)+image[4*(y1*w+x1)+c]*fx;
                int sample=(top*(256-fy)+bottom*fy)>>16;
                int base=c==0?15:c==1?18:24;
                pixel|=(uint32_t)((sample*light+base*(255-light))/255)<<(16-8*c);
            }
            out[y*width+x]=pixel;
        }
    }
}
