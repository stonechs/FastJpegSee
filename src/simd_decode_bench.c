#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <turbojpeg.h>

static double now_seconds(void) { struct timespec t; timespec_get(&t, TIME_UTC); return (double)t.tv_sec + t.tv_nsec / 1e9; }

static unsigned char *load_file(const char *path, size_t *size)
{
  FILE *f = fopen(path, "rb"); long n; unsigned char *p;
  if (!f || fseek(f, 0, SEEK_END) || (n = ftell(f)) <= 0 || fseek(f, 0, SEEK_SET)) { if (f) fclose(f); return NULL; }
  p = (unsigned char *)malloc((size_t)n);
  if (!p || fread(p, 1, (size_t)n, f) != (size_t)n) { free(p); fclose(f); return NULL; }
  fclose(f); *size = (size_t)n; return p;
}

int main(int argc, char **argv)
{
  const char *mode = argc > 1 ? argv[1] : "auto";
  const char *path = argc > 2 ? argv[2] : "work/1080p_test.jpg";
  int flags = 0, width, height, subsamp, colorspace, count = 0;
  size_t size; unsigned char *jpeg = load_file(path, &size), *rgb;
  tjhandle h; double start, elapsed;
  if (!jpeg) { fprintf(stderr, "Cannot read %s\n", path); return 1; }
  if (!strcmp(mode, "mmx")) flags = TJFLAG_FORCEMMX;
  else if (!strcmp(mode, "sse2")) flags = TJFLAG_FORCESSE2;
  else if (strcmp(mode, "auto")) { fprintf(stderr, "Mode must be auto, mmx, or sse2\n"); free(jpeg); return 2; }
  h = tjInitDecompress();
  if (!h || tjDecompressHeader3(h, jpeg, (unsigned long)size, &width, &height, &subsamp, &colorspace) < 0) {
    fprintf(stderr, "JPEG header error: %s\n", tjGetErrorStr()); if (h) tjDestroy(h); free(jpeg); return 1;
  }
  rgb = (unsigned char *)malloc((size_t)width * height * 3);
  if (!rgb) { tjDestroy(h); free(jpeg); return 1; }
  if (tjDecompress2(h, jpeg, (unsigned long)size, rgb, width, 0, height, TJPF_RGB, flags) < 0) {
    fprintf(stderr, "Decode error (%s): %s\n", mode, tjGetErrorStr()); free(rgb); tjDestroy(h); free(jpeg); return 1;
  }
  start = now_seconds();
  do {
    if (tjDecompress2(h, jpeg, (unsigned long)size, rgb, width, 0, height, TJPF_RGB, flags) < 0) {
      fprintf(stderr, "Decode error (%s): %s\n", mode, tjGetErrorStr()); free(rgb); tjDestroy(h); free(jpeg); return 1;
    }
    count++; elapsed = now_seconds() - start;
  } while (elapsed < 2.0);
  printf("Path: %s; mode: %s; JPEG: %zu bytes; %d x %d; iterations: %d\n", sizeof(void*) == 8 ? "x64" : "x86", mode, size, width, height, count);
  printf("Average: %.3f ms; throughput: %.2f images/s\n", elapsed * 1000.0 / count, count / elapsed);
  free(rgb); tjDestroy(h); free(jpeg); return 0;
}
