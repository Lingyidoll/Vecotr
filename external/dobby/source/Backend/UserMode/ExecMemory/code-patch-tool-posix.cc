
#include "dobby/dobby_internal.h"
#include "core/arch/Cpu.h"

#include <inttypes.h>
#include <stdio.h>
#include <unistd.h>
#include <sys/mman.h>
#include <string.h>

#if !defined(__APPLE__)

struct VmaInfo {
  uintptr_t start;
  uintptr_t end;
  int prot;
  bool file_backed;
};

// Query the VMA listed in /proc/self/maps which contains the given address.
static bool QueryContainingVma(uintptr_t address, VmaInfo *info) {
  FILE *fp = fopen("/proc/self/maps", "r");
  if (fp == nullptr)
    return false;

  bool found = false;
  char line[1024];
  while (fgets(line, sizeof(line), fp) != nullptr) {
    uintptr_t start = 0, end = 0;
    char perms[8] = {0};
    int path_pos = -1;
    if (sscanf(line, "%" PRIxPTR "-%" PRIxPTR " %7s %*s %*s %*s%n", &start, &end, perms, &path_pos) != 3)
      continue;
    if (address < start || address >= end)
      continue;

    int prot = 0;
    if (perms[0] == 'r')
      prot |= PROT_READ;
    if (perms[1] == 'w')
      prot |= PROT_WRITE;
    if (perms[2] == 'x')
      prot |= PROT_EXEC;

    // A file-backed mapping carries an absolute path (starting with '/') after
    // the inode field; anonymous and special mappings ([heap], [vdso], ...) do not.
    bool file_backed = false;
    if (path_pos >= 0) {
      const char *path = line + path_pos;
      while (*path == ' ' || *path == '\t')
        path++;
      file_backed = (*path == '/');
    }

    info->start = start;
    info->end = end;
    info->prot = prot;
    info->file_backed = file_backed;
    found = true;
    break;
  }
  fclose(fp);
  return found;
}

PUBLIC int DobbyCodePatch(void *address, uint8_t *buffer, uint32_t buffer_size) {
#if defined(__ANDROID__) || defined(__linux__)
  int page_size = (int)sysconf(_SC_PAGESIZE);
  uintptr_t patch_page = ALIGN_FLOOR(address, page_size);
  uintptr_t patch_end_page = ALIGN_FLOOR((uintptr_t)address + buffer_size, page_size);

  // Prefer patching with whole-VMA granularity for file-backed executable
  // mappings (e.g. libart.so's .text). mprotect'ing one page at a time forces
  // the kernel to split the big file-backed VMA on every hook, which fragments
  // the address space around libart.so. Reassembling the whole segment's
  // permissions keeps the mapping topology intact.
  VmaInfo vma;
  bool whole_vma = QueryContainingVma((uintptr_t)address, &vma) && vma.file_backed &&
                   (vma.prot & PROT_EXEC) &&
                   (uintptr_t)address + buffer_size <= vma.end;
  if (whole_vma) {
    void *vma_base = (void *)vma.start;
    size_t vma_len = vma.end - vma.start;
    if (mprotect(vma_base, vma_len, vma.prot | PROT_WRITE) != 0) {
      whole_vma = false;
    } else {
      memcpy(address, buffer, buffer_size);
      mprotect(vma_base, vma_len, vma.prot);
      addr_t clear_start_ = (addr_t)address;
      ClearCache((void *)clear_start_, (void *)(clear_start_ + buffer_size));
      return 0;
    }
  }
  if (!whole_vma) {
    // change page permission as rwx
    mprotect((void *)patch_page, page_size, PROT_READ | PROT_WRITE | PROT_EXEC);
    if (patch_page != patch_end_page) {
      mprotect((void *)patch_end_page, page_size, PROT_READ | PROT_WRITE | PROT_EXEC);
    }

    // patch buffer
    memcpy(address, buffer, buffer_size);

    // restore page permission
    mprotect((void *)patch_page, page_size, PROT_READ | PROT_EXEC);
    if (patch_page != patch_end_page) {
      mprotect((void *)patch_end_page, page_size, PROT_READ | PROT_EXEC);
    }

    addr_t clear_start_ = (addr_t)address;
    ClearCache((void *)clear_start_, (void *)(clear_start_ + buffer_size));
  }
#endif
  return 0;
}

#endif