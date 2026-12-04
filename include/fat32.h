#pragma once

/*
 * fat32.h - on-disk FAT32 structures and the low-level image layer.
 *
 * Everything that touches raw sectors, clusters, or the FAT lives behind this
 * interface so that the command code never has to do offset arithmetic itself.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

/* Directory entry attribute bits (FAT spec section 6). */
#define ATTR_READ_ONLY 0x01
#define ATTR_HIDDEN 0x02
#define ATTR_SYSTEM 0x04
#define ATTR_VOLUME_ID 0x08
#define ATTR_DIRECTORY 0x10
#define ATTR_ARCHIVE 0x20
#define ATTR_LONG_NAME (ATTR_READ_ONLY | ATTR_HIDDEN | ATTR_SYSTEM | ATTR_VOLUME_ID)
#define ATTR_LONG_NAME_MASK 0x3F

#define DIR_ENTRY_SIZE 32
#define DIR_NAME_LEN 11
#define DIR_ENTRY_FREE 0xE5 /* DIR_Name[0] of a deleted entry */
#define DIR_ENTRY_END 0x00  /* DIR_Name[0] of a free entry with none after it */

/* FAT entry values (only the low 28 bits are meaningful on FAT32). */
#define FAT_ENTRY_MASK 0x0FFFFFFF
#define FAT_FREE 0x00000000
#define FAT_EOC 0x0FFFFFFF

/* BIOS Parameter Block + FAT32 extended boot sector (first 90 bytes). */
typedef struct __attribute__((packed)) {
    uint8_t BS_jmpBoot[3];
    uint8_t BS_OEMName[8];
    uint16_t BPB_BytsPerSec;
    uint8_t BPB_SecPerClus;
    uint16_t BPB_RsvdSecCnt;
    uint8_t BPB_NumFATs;
    uint16_t BPB_RootEntCnt;
    uint16_t BPB_TotSec16;
    uint8_t BPB_Media;
    uint16_t BPB_FATSz16;
    uint16_t BPB_SecPerTrk;
    uint16_t BPB_NumHeads;
    uint32_t BPB_HiddSec;
    uint32_t BPB_TotSec32;
    uint32_t BPB_FATSz32;
    uint16_t BPB_ExtFlags;
    uint16_t BPB_FSVer;
    uint32_t BPB_RootClus;
    uint16_t BPB_FSInfo;
    uint16_t BPB_BkBootSec;
    uint8_t BPB_Reserved[12];
    uint8_t BS_DrvNum;
    uint8_t BS_Reserved1;
    uint8_t BS_BootSig;
    uint32_t BS_VolID;
    uint8_t BS_VolLab[11];
    uint8_t BS_FilSysType[8];
} BootSector;

/* 32-byte short-name directory entry. */
typedef struct __attribute__((packed)) {
    uint8_t DIR_Name[DIR_NAME_LEN];
    uint8_t DIR_Attr;
    uint8_t DIR_NTRes;
    uint8_t DIR_CrtTimeTenth;
    uint16_t DIR_CrtTime;
    uint16_t DIR_CrtDate;
    uint16_t DIR_LstAccDate;
    uint16_t DIR_FstClusHI;
    uint16_t DIR_WrtTime;
    uint16_t DIR_WrtDate;
    uint16_t DIR_FstClusLO;
    uint32_t DIR_FileSize;
} DirEntry;

/* State of the mounted image plus values derived from the BPB. */
typedef struct {
    FILE *fp;                   /* image opened read/write */
    char image_name[256];       /* base name shown in the prompt */
    BootSector bpb;             /* raw boot sector fields */
    long image_size;            /* size of the image file in bytes */
    uint32_t fat_size;          /* sectors occupied by one FAT */
    uint32_t first_data_sector; /* first sector of cluster #2 */
    uint32_t data_clusters;     /* clusters in the data region */
    uint32_t fat_entries;       /* 32-bit entries that fit in one FAT */
    uint32_t max_cluster;       /* highest valid cluster number */
    uint32_t bytes_per_cluster;
    bool fsinfo_valid;          /* FSInfo sector found with good signatures */
    uint32_t free_count;        /* FSInfo free-cluster count */
    uint32_t next_free;         /* FSInfo next-free hint */
    uint8_t *zero_cluster;      /* cluster-sized buffer of zeros */
} FatImage;

extern FatImage fs;

/* Mounting */
bool fs_mount(const char *path);
void fs_unmount(void);

/* Raw byte access to the image */
bool read_bytes(long offset, void *buf, size_t len);
bool write_bytes(long offset, const void *buf, size_t len);

/* Cluster geometry */
bool is_valid_cluster(uint32_t cluster);
long cluster_to_offset(uint32_t cluster);

/* FAT access */
uint32_t fat_get(uint32_t cluster);
bool fat_set(uint32_t cluster, uint32_t value);
uint32_t chain_next(uint32_t cluster);
uint32_t chain_nth(uint32_t first, uint32_t index);
uint32_t chain_last(uint32_t first);

/* Allocation */
uint32_t alloc_cluster(uint32_t prev);
void free_chain(uint32_t first);
