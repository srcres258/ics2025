#include <fs.h>

size_t ramdisk_read(void *buf, size_t offset, size_t len);
size_t ramdisk_write(const void *buf, size_t offset, size_t len);
size_t serial_write(const void *buf, size_t offset, size_t len);
size_t events_read(void *buf, size_t offset, size_t len);
size_t dispinfo_read(void *buf, size_t offset, size_t len);
size_t fb_write(const void *buf, size_t offset, size_t len);
size_t sbctl_read(void *buf, size_t offset, size_t len);
size_t sbctl_write(const void *buf, size_t offset, size_t len);
size_t sb_write(const void *buf, size_t offset, size_t len);

typedef size_t (*ReadFn) (void *buf, size_t offset, size_t len);
typedef size_t (*WriteFn) (const void *buf, size_t offset, size_t len);

typedef struct {
  char *name;
  size_t size;
  size_t disk_offset;
  size_t open_offset;
  ReadFn read;
  WriteFn write;
} Finfo;

enum {FD_STDIN, FD_STDOUT, FD_STDERR, FD_EVENTS};

size_t invalid_read(void *buf, size_t offset, size_t len) {
  panic("should not reach here");
  return 0;
}

size_t invalid_write(const void *buf, size_t offset, size_t len) {
  panic("should not reach here");
  return 0;
}

/* This is the information about all files in disk. */
static Finfo file_table[] __attribute__((used)) = {
  [FD_STDIN]  = {"stdin", 0, 0, 0, invalid_read, invalid_write},
  [FD_STDOUT] = {"stdout", 0, 0, 0, invalid_read, serial_write},
  [FD_STDERR] = {"stderr", 0, 0, 0, invalid_read, serial_write},
  {"/dev/events", 0, 0, 0, events_read, invalid_write},
  {"/proc/dispinfo", 0, 0, 0, dispinfo_read, invalid_write},
  {"/dev/fb", 0, 0, 0, invalid_read, fb_write},
  {"/dev/sbctl", 0, 0, 0, sbctl_read, sbctl_write},
  {"/dev/sb", 0, 0, 0, invalid_read, sb_write},
#include "files.h"
};

#define NR_FILES (sizeof(file_table) / sizeof(file_table[0]))

void init_fs() {
  AM_GPU_CONFIG_T cfg = io_read(AM_GPU_CONFIG);
  file_table[5].size = cfg.width * cfg.height * sizeof(uint32_t);
}

int fs_open(const char *pathname, int flags, int mode) {
  for (int i = 0; i < NR_FILES; i++) {
    if (strcmp(file_table[i].name, pathname) == 0) {
      file_table[i].open_offset = 0;
      return i;
    }
  }
  panic("file %s not found", pathname);
  return -1;
}

size_t fs_read(int fd, void *buf, size_t len) {
  if (fd < 0 || fd >= NR_FILES) {
    panic("invalid fd %d", fd);
    return 0;
  }
  Finfo *f = &file_table[fd];

  if (f->read) {
    return f->read(buf, f->open_offset, len);
  }

  size_t real_len = len;
  if (f->open_offset + len > f->size) {
    real_len = f->size - f->open_offset;
  }
  size_t ret = ramdisk_read(buf, f->disk_offset + f->open_offset, real_len);
  f->open_offset += ret;
  return ret;
}

size_t fs_write(int fd, const void *buf, size_t len) {
  if (fd < 0 || fd >= NR_FILES) {
    panic("invalid fd %d", fd);
    return 0;
  }
  Finfo *f = &file_table[fd];

  if (f->write) {
    return f->write(buf, f->open_offset, len);
  }

  size_t real_len = len;
  if (f->open_offset + len > f->size) {
    real_len = f->size - f->open_offset;
  }
  size_t ret = ramdisk_write(buf, f->disk_offset + f->open_offset, real_len);
  f->open_offset += ret;
  return ret;
}

size_t fs_lseek(int fd, size_t offset, int whence) {
  if (fd < 0 || fd >= NR_FILES) {
    panic("invalid fd %d", fd);
    return 0;
  }
  Finfo *f = &file_table[fd];
  switch (whence) {
    case SEEK_SET:
      f->open_offset = offset;
      break;
    case SEEK_CUR:
      f->open_offset += offset;
      break;
    case SEEK_END:
      f->open_offset = f->size + offset;
      break;
    default:
      panic("invalid whence %d", whence);
  }
  /* clamp to file bounds */
  if (f->open_offset > f->size) {
    f->open_offset = f->size;
  }
  return f->open_offset;
}

int fs_close(int fd) {
  return 0;
}

const char *fd_name(int fd) {
  if (fd >= 0 && fd < NR_FILES) {
    return file_table[fd].name;
  }
  return "???";
}
