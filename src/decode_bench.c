#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <time.h>
#include <turbojpeg.h>

static double now_seconds(void)
{
  struct timespec ts;
  timespec_get(&ts, TIME_UTC);
  return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static unsigned char *read_file(const char *path, size_t *size)
{
  FILE *f = fopen(path, "rb");
  long length;
  unsigned char *data;
  if (!f) return NULL;
  if (fseek(f, 0, SEEK_END) != 0 || (length = ftell(f)) <= 0 ||
      fseek(f, 0, SEEK_SET) != 0) { fclose(f); return NULL; }
  data = (unsigned char *)malloc((size_t)length);
  if (!data || fread(data, 1, (size_t)length, f) != (size_t)length) {
    free(data); fclose(f); return NULL;
  }
  fclose(f);
  *size = (size_t)length;
  return data;
}

int main(int argc, char **argv)
{
  const char *path = argc > 1 ? argv[1] : "work/1080p_test.jpg";
  size_t jpeg_size = 0;
  unsigned char *jpeg = read_file(path, &jpeg_size), *rgb = NULL;
  tjhandle decoder = NULL;
  int width, height, subsamp, colorspace, iterations = 0;
  double start, elapsed;

  if (!jpeg) { fprintf(stderr, "Cannot read JPEG: %s\n", path); return 1; }
  decoder = tj3Init(TJINIT_DECOMPRESS);
  if (!decoder || tj3DecompressHeader(decoder, jpeg, jpeg_size) < 0) {
    fprintf(stderr, "JPEG header error: %s\n", decoder ? tj3GetErrorStr(decoder) : "decoder init failed");
    free(jpeg); if (decoder) tj3Destroy(decoder); return 1;
  }
  width = tj3Get(decoder, TJPARAM_JPEGWIDTH);
  height = tj3Get(decoder, TJPARAM_JPEGHEIGHT);
  subsamp = tj3Get(decoder, TJPARAM_SUBSAMP);
  colorspace = tj3Get(decoder, TJPARAM_COLORSPACE);
  rgb = (unsigned char *)malloc((size_t)width * height * 3);
  if (!rgb) { fprintf(stderr, "Cannot allocate RGB output\n"); tj3Destroy(decoder); free(jpeg); return 1; }

  /* Warm up once; timing excludes file I/O, header parsing and allocation. */
  if (tj3Decompress8(decoder, jpeg, jpeg_size, rgb, 0, TJPF_RGB) < 0) {
    fprintf(stderr, "Decode error: %s\n", tj3GetErrorStr(decoder));
    free(rgb); tj3Destroy(decoder); free(jpeg); return 1;
  }
  start = now_seconds();
  do {
    if (tj3Decompress8(decoder, jpeg, jpeg_size, rgb, 0, TJPF_RGB) < 0) {
      fprintf(stderr, "Decode error: %s\n", tj3GetErrorStr(decoder));
      free(rgb); tj3Destroy(decoder); free(jpeg); return 1;
    }
    iterations++;
    elapsed = now_seconds() - start;
  } while (elapsed < 2.0);

  printf("Library: libjpeg-turbo 3.2.1 (TurboJPEG API, RGB output)\n");
  printf("Image: %s\nJPEG bytes: %zu\nDimensions: %d x %d\n", path, jpeg_size, width, height);
  printf("Subsampling enum: %d; JPEG colorspace enum: %d\n", subsamp, colorspace);
  printf("Timed iterations: %d\nAverage decode: %.3f ms\nThroughput: %.2f images/s\n",
         iterations, elapsed * 1000.0 / iterations, iterations / elapsed);
  free(rgb); tj3Destroy(decoder); free(jpeg);
  return 0;
}
