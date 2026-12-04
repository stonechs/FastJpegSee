#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <jpeglib.h>

static unsigned char *load_file(const char *path, size_t *size)
{
  FILE *f = fopen(path, "rb"); long n; unsigned char *p;
  if (!f || fseek(f, 0, SEEK_END) || (n = ftell(f)) <= 0 || fseek(f, 0, SEEK_SET)) { if (f) fclose(f); return NULL; }
  p = (unsigned char *)malloc((size_t)n);
  if (!p || fread(p, 1, (size_t)n, f) != (size_t)n) { free(p); fclose(f); return NULL; }
  fclose(f); *size = (size_t)n; return p;
}

static double now_seconds(void) { struct timespec t; timespec_get(&t, TIME_UTC); return (double)t.tv_sec + t.tv_nsec / 1e9; }

int main(int argc, char **argv)
{
  const char *path = argc > 1 ? argv[1] : "work/1080p_test.jpg";
  size_t size; unsigned char *jpeg = load_file(path, &size), *rgb;
  struct jpeg_decompress_struct cinfo;
  struct jpeg_error_mgr jerr;
  int width, height, row_bytes, count = 0;
  double start, elapsed;
  if (!jpeg) { fprintf(stderr, "Cannot read %s\n", path); return 1; }
  memset(&cinfo, 0, sizeof(cinfo));
  cinfo.err = jpeg_std_error(&jerr);
  jpeg_create_decompress(&cinfo);
  jpeg_mem_src(&cinfo, jpeg, (unsigned long)size);
  jpeg_read_header(&cinfo, TRUE);
  cinfo.out_color_space = JCS_RGB;
  width = (int)cinfo.image_width; height = (int)cinfo.image_height; row_bytes = width * 3;
  rgb = (unsigned char *)malloc((size_t)row_bytes * height);
  if (!rgb) { jpeg_destroy_decompress(&cinfo); free(jpeg); return 1; }

  /* Warm-up, then time repeated full header + decode passes. */
  for (int pass = 0; pass < 1; pass++) {
    jpeg_start_decompress(&cinfo);
    while (cinfo.output_scanline < cinfo.output_height) {
      JSAMPROW row = rgb + (size_t)cinfo.output_scanline * row_bytes;
      jpeg_read_scanlines(&cinfo, &row, 1);
    }
    jpeg_finish_decompress(&cinfo);
  }
  start = now_seconds();
  do {
    jpeg_abort_decompress(&cinfo);
    jpeg_mem_src(&cinfo, jpeg, (unsigned long)size);
    jpeg_read_header(&cinfo, TRUE);
    cinfo.out_color_space = JCS_RGB;
    jpeg_start_decompress(&cinfo);
    while (cinfo.output_scanline < cinfo.output_height) {
      JSAMPROW row = rgb + (size_t)cinfo.output_scanline * row_bytes;
      jpeg_read_scanlines(&cinfo, &row, 1);
    }
    jpeg_finish_decompress(&cinfo);
    count++; elapsed = now_seconds() - start;
  } while (elapsed < 2.0);
  printf("API: libjpeg (JPEG only), %s-bit build; image %d x %d; JPEG %zu bytes\n",
         sizeof(void*) == 4 ? "32" : "64", width, height, size);
  printf("Iterations: %d; average: %.3f ms; throughput: %.2f images/s\n",
         count, elapsed * 1000.0 / count, count / elapsed);
  free(rgb); jpeg_destroy_decompress(&cinfo); free(jpeg); return 0;
}
