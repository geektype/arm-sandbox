#include "fdt.h"
#include "common.h" // IWYU pragma: keep
#include "stddef.h"
#include "stdint.h"
#include "string.h"

// Byte-swap a 32-bit value (FDT is big-endian, we run little-endian).
uint32_t swap_endian(uint32_t value) {
  return ((value & 0xFF000000) >> 24) | ((value & 0x00FF0000) >> 8) |
         ((value & 0x0000FF00) << 8) | ((value & 0x000000FF) << 24);
}

// Validate the FDT magic/version and fill out the parsed header struct.
int parse_fdt_header(uint32_t *fdt_start, struct fdt_header *header) {
  uint32_t magic = swap_endian(fdt_start[FDT_HEADER_MAGIC_OFFSET]);
  if (magic != FDT_MAGIC)
    return FDT_ERR_INVALID_MAGIC;

  header->totalsize = swap_endian(fdt_start[FDT_HEADER_TOTALSIZE_OFFSET]);
  if (header->totalsize > FDT_MAX_SIZE)
    return FDT_ERR_TOO_BIG;

  uint32_t struct_offset = swap_endian(fdt_start[FDT_HEADER_STRUCT_OFFSET]);
  uint32_t string_offset = swap_endian(fdt_start[FDT_HEADER_STRINGS_OFFSET]);
  uint32_t mem_offset = swap_endian(fdt_start[FDT_HEADER_MEM_OFFSET]);

  header->struct_block = (uint32_t *)((uint8_t *)fdt_start + struct_offset);
  header->string_block = (uint32_t *)((uint8_t *)fdt_start + string_offset);
  header->mem_block = (uint32_t *)((uint8_t *)fdt_start + mem_offset);

  header->version = swap_endian(fdt_start[FDT_HEADER_VERSION_OFFSET]);
  header->last_comp_version =
      swap_endian(fdt_start[FDT_HEADER_COMP_VERSION_OFFSET]);
  if (header->version != 17 || header->last_comp_version != 16)
    return FDT_ERR_INCOMPATIBLE_VERSION;

  header->boot_cpuid_phys = swap_endian(fdt_start[FDT_HEADER_CPUID_OFFSET]);
  header->size_dt_strings = swap_endian(fdt_start[FDT_HEADER_STRING_S_OFFSET]);
  header->size_dt_struct = swap_endian(fdt_start[FDT_HEADER_STRUCT_S_OFFSET]);

  return FDT_SUCCESS;
}

// Look up a property in the `aliases` node by key, copying its value into val.
int fdt_get_alias(struct fdt_header *header, char *key, char *val) {
  uint32_t token;

  uint32_t *p = header->struct_block;
  char current_node[20] = {0};

  while (1) {
    token = swap_endian(*p);
    p++;

    switch (token) {
    case FDT_BEGIN_NODE: {
      const char *name = (const char *)p;
      uint32_t len = k_strlen(name) + 1;
      clear_string(current_node, sizeof(current_node));
      k_strcpy(current_node, name);
      uint32_t len_aligned = (len + 3) & ~3;
      p += len_aligned / 4;
      break;
    }
    case FDT_PROP: {
      uint32_t len = swap_endian(p[0]);
      uint32_t nameoff = swap_endian(p[1]);
      const char *prop_name =
          (char *)(((uint8_t *)header->string_block) + nameoff);
      if (k_strcmp(current_node, "aliases") == 0) {
        if (k_strcmp(prop_name, key) == 0) {
          char *value = (char *)(p + 2);
          k_strcpy(val, value);
          return 0;
        }
      }

      size_t val_aligned = (len + 3) & ~3;
      p += 2 + (val_aligned / 4);
      break;
    }
    case FDT_END_NODE: {
      break;
    }
    case FDT_NOP: {
      break;
    }
    case FDT_END: {
      return -1;
    }
    default: {
      return -1;
    }
    }
  }

  return -1;
}

// Flat-walk the struct block to find a property by node name + prop name,
// returning a pointer to the raw (big-endian) value via val.
// TODO: Hanlde paths propperly
int fdt_get_node_prop(struct fdt_header *header, char *path, char *prop,
                      const void **val) {
  uint32_t token;

  // start address of struct block
  uint32_t *p = header->struct_block;
  uint8_t depth = 0;
  uint8_t desiredDepth = 0;

  while (1) {
    // token id
    token = swap_endian(*p);
    // next 4 byte segment
    p++;

    switch (token) {
    case FDT_BEGIN_NODE: {
      depth += 1;
      const char *name = (const char *)p;

      if (k_strcmp(name, path) == 0) {
        desiredDepth = depth;
      }

      uint32_t len = k_strlen(name) + 1;
      uint32_t len_aligned = (len + 3) & ~3;

      // jump to next token after name
      p += len_aligned / 4;
      break;
    }
    case FDT_PROP: {
      uint32_t len = swap_endian(p[0]);
      uint32_t nameoff = swap_endian(p[1]);
      const char *prop_name =
          (char *)(((uint8_t *)header->string_block) + nameoff);
      if ((k_strcmp(prop_name, prop) == 0) && (depth == desiredDepth)) {
        *val = (const void *)(p + 2);
        return 0;
      }

      size_t val_aligned = (len + 3) & ~3;
      p += 2 + (val_aligned / 4);
      break;
    }
    case FDT_END_NODE: {
      if (depth == desiredDepth)
        desiredDepth = 0;
      depth -= 1;
      break;
    }
    case FDT_NOP: {
      break;
    }
    case FDT_END: {
      return -1;
    }
    default: {
      return -1;
    }
    }
  }

  return -1;
}
