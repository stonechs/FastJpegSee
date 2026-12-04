#include <stdio.h>
int main(void) {
  FILE *f=fopen("work/1080p_test.ppm","wb");
  if(!f) return 1;
  fputs("P6\n1920 1080\n255\n",f);
  for(int y=0;y<1080;y++) for(int x=0;x<1920;x++) {
    unsigned char p[3];
    p[0]=(unsigned char)((x*3+y/3+(x*y)%97)&255);
    p[1]=(unsigned char)((y*5+x/4+((x/24)^(y/24))*7)&255);
    p[2]=(unsigned char)(((x/3) + (y/2) + ((x*13+y*17)%89))&255);
    fwrite(p,1,3,f);
  }
  return fclose(f)!=0;
}
