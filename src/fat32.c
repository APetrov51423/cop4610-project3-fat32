/*
 * fat32.c - low-level access to the FAT32 image: mounting, sector/cluster
 * arithmetic, reading and writing FAT entries, and cluster allocation.
 */

#include "fat32.h"

#include <stdlib.h>
#include <string.h>

FatImage fs;

/* FSInfo sector layout (FAT spec section 5). */
#define FSI_LEAD_SIG 0x41615252
#define FSI_STRUC_SIG 0x61417272
#define FSI_STRUC_SIG_OFFSET 484
#define FSI_FREE_COUNT_OFFSET 488
#define FSI_NEXT_FREE_OFFSET 492
#define FSI_UNKNOWN 0xFFFFFFFF

#define BOOT_SIGNATURE_OFFSET 510
#define MIN_FAT32_CLUSTERS 65525

/* ---------- raw byte access ---------- */

bool read_bytes(long offset, void *buf, size_t len)
{
    if (fseek(fs.fp, offset, SEEK_SET) != 0)
        return false;
    return fread(buf, 1, len, fs.fp) == len;
}

bool write_bytes(long offset, const void *buf, size_t len)
{
    if (fseek(fs.fp, offset, SEEK_SET) != 0)
        return false;
    if (fwrite(buf, 1, len, fs.fp) != len)
        return false;
    return fflush(fs.fp) == 0;
}

/* ---------- FSInfo bookkeeping ---------- */

static long fsinfo_offset(void)
{
    return (long)fs.bpb.BPB_FSInfo * fs.bpb.BPB_BytsPerSec;
}

/* Reads the FSInfo sector; it is advisory, so a bad one is simply ignored. */
static void fsinfo_load(void)
{
    uint32_t lead = 0, struc = 0;

    fs.fsinfo_valid = false;
    if (fs.bpb.BPB_FSInfo == 0 || fs.bpb.BPB_FSInfo >= fs.bpb.BPB_RsvdSecCnt)
        return;
    if (!read_bytes(fsinfo_offset(), &lead, sizeof(lead)) ||
        !read_bytes(fsinfo_offset() + FSI_STRUC_SIG_OFFSET, &struc, sizeof(struc)))
        return;
    if (lead != FSI_LEAD_SIG || struc != FSI_STRUC_SIG)
        return;
    read_bytes(fsinfo_offset() + FSI_FREE_COUNT_OFFSET, &fs.free_count, 4);
    read_bytes(fsinfo_offset() + FSI_NEXT_FREE_OFFSET, &fs.next_free, 4);
    fs.fsinfo_valid = true;
}

/* Writes the in-memory free count / next-free hint back to the FSInfo sector. */
static void fsinfo_store(void)
{
    if (!fs.fsinfo_valid)
        return;
    write_bytes(fsinfo_offset() + FSI_FREE_COUNT_OFFSET, &fs.free_count, 4);
    write_bytes(fsinfo_offset() + FSI_NEXT_FREE_OFFSET, &fs.next_free, 4);
}

/* ---------- mounting ---------- */

/* Copies the last path component of path into fs.image_name. */
static void set_image_name(const char *path)
{
    const char *base = strrchr(path, '/');

    base = base ? base + 1 : path;
    snprintf(fs.image_name, sizeof(fs.image_name), "%s", base);
}

/* Checks that the boot sector describes a FAT32 volume we can work with. */
static bool validate_boot_sector(void)
{
    const BootSector *b = &fs.bpb;
    uint8_t sig[2] = {0, 0};
    uint16_t bps = b->BPB_BytsPerSec;
    uint8_t spc = b->BPB_SecPerClus;

    if (!read_bytes(BOOT_SIGNATURE_OFFSET, sig, sizeof(sig)))
        return false;
    if (sig[0] != 0x55 || sig[1] != 0xAA)
        return false;
    if (bps != 512 && bps != 1024 && bps != 2048 && bps != 4096)
        return false;
    if (spc == 0 || (spc & (spc - 1)) != 0)
        return false;
    if (b->BPB_RsvdSecCnt == 0 || b->BPB_NumFATs == 0)
        return false;
    /* FAT32 volumes keep the FAT size in the 32-bit field only. */
    return b->BPB_FATSz16 == 0 && b->BPB_FATSz32 != 0;
}

/* Derives region boundaries and counts from the BPB (FAT spec section 3.5). */
static bool compute_geometry(void)
{
    const BootSector *b = &fs.bpb;
    uint32_t total_sectors = b->BPB_TotSec16 ? b->BPB_TotSec16 : b->BPB_TotSec32;

    fs.fat_size = b->BPB_FATSz32;
    fs.first_data_sector = b->BPB_RsvdSecCnt + b->BPB_NumFATs * fs.fat_size;
    if (total_sectors <= fs.first_data_sector)
        return false;

    fs.data_clusters = (total_sectors - fs.first_data_sector) / b->BPB_SecPerClus;
    fs.fat_entries = fs.fat_size * b->BPB_BytsPerSec / 4;
    fs.bytes_per_cluster = (uint32_t)b->BPB_BytsPerSec * b->BPB_SecPerClus;

    /* Highest cluster number is CountOfClusters + 1, limited by the FAT size. */
    fs.max_cluster = fs.data_clusters + 1;
    if (fs.max_cluster > fs.fat_entries - 1)
        fs.max_cluster = fs.fat_entries - 1;

    return fs.data_clusters >= MIN_FAT32_CLUSTERS;
}

bool fs_mount(const char *path)
{
    memset(&fs, 0, sizeof(fs));

    fs.fp = fopen(path, "r+b");
    if (fs.fp == NULL) {
        printf("Error: image file '%s' does not exist or cannot be opened.\n", path);
        return false;
    }
    set_image_name(path);

    fseek(fs.fp, 0, SEEK_END);
    fs.image_size = ftell(fs.fp);

    if (!read_bytes(0, &fs.bpb, sizeof(fs.bpb)) || !validate_boot_sector() ||
        !compute_geometry() || !is_valid_cluster(fs.bpb.BPB_RootClus)) {
        printf("Error: '%s' is not a valid FAT32 image.\n", path);
        fclose(fs.fp);
        fs.fp = NULL;
        return false;
    }

    fs.zero_cluster = calloc(1, fs.bytes_per_cluster);
    if (fs.zero_cluster == NULL) {
        printf("Error: out of memory.\n");
        fclose(fs.fp);
        fs.fp = NULL;
        return false;
    }

    fsinfo_load();
    return true;
}

void fs_unmount(void)
{
    if (fs.fp != NULL) {
        fsinfo_store();
        fclose(fs.fp);
        fs.fp = NULL;
    }
    free(fs.zero_cluster);
    fs.zero_cluster = NULL;
}

/* ---------- cluster geometry ---------- */

bool is_valid_cluster(uint32_t cluster)
{
    return cluster >= 2 && cluster <= fs.max_cluster;
}

/* Byte offset of the first sector of a data cluster. */
long cluster_to_offset(uint32_t cluster)
{
    long sector = (long)(cluster - 2) * fs.bpb.BPB_SecPerClus + fs.first_data_sector;

    return sector * fs.bpb.BPB_BytsPerSec;
}

/* ---------- FAT access ---------- */

/* Byte offset of the FAT entry for cluster in FAT number fat_index (0-based). */
static long fat_entry_offset(uint32_t cluster, uint32_t fat_index)
{
    long fat_start = (long)fs.bpb.BPB_RsvdSecCnt + (long)fat_index * fs.fat_size;

    return fat_start * fs.bpb.BPB_BytsPerSec + (long)cluster * 4;
}

uint32_t fat_get(uint32_t cluster)
{
    uint32_t value = 0;

    if (!read_bytes(fat_entry_offset(cluster, 0), &value, sizeof(value)))
        return FAT_EOC;
    return value & FAT_ENTRY_MASK;
}

/* Updates the entry in every FAT copy, preserving the reserved high 4 bits. */
bool fat_set(uint32_t cluster, uint32_t value)
{
    for (uint32_t i = 0; i < fs.bpb.BPB_NumFATs; i++) {
        long offset = fat_entry_offset(cluster, i);
        uint32_t old = 0;

        if (!read_bytes(offset, &old, sizeof(old)))
            return false;
        old = (old & ~FAT_ENTRY_MASK) | (value & FAT_ENTRY_MASK);
        if (!write_bytes(offset, &old, sizeof(old)))
            return false;
    }
    return true;
}

/* Next cluster in a chain, or 0 if cluster is the last one. */
uint32_t chain_next(uint32_t cluster)
{
    uint32_t next = fat_get(cluster);

    return is_valid_cluster(next) ? next : 0;
}

/* The index-th cluster (0-based) of the chain starting at first, or 0. */
uint32_t chain_nth(uint32_t first, uint32_t index)
{
    uint32_t cluster = is_valid_cluster(first) ? first : 0;

    for (uint32_t i = 0; i < index && cluster != 0; i++)
        cluster = chain_next(cluster);
    return cluster;
}

/* Last cluster of the chain starting at first. */
uint32_t chain_last(uint32_t first)
{
    uint32_t cluster = first;
    uint32_t next;
    uint32_t steps = 0;

    while ((next = chain_next(cluster)) != 0 && steps++ < fs.data_clusters)
        cluster = next;
    return cluster;
}

/* ---------- allocation ---------- */

/*
 * Finds a free cluster, zeroes it, marks it end-of-chain, and (if prev is a
 * valid cluster) links prev to it. Returns the new cluster or 0 if full.
 */
uint32_t alloc_cluster(uint32_t prev)
{
    uint32_t start = 2;

    if (fs.fsinfo_valid && is_valid_cluster(fs.next_free))
        start = fs.next_free;

    for (uint32_t i = 0; i < fs.data_clusters; i++) {
        uint32_t cluster = 2 + (start - 2 + i) % fs.data_clusters;

        if (fat_get(cluster) != FAT_FREE)
            continue;

        if (!write_bytes(cluster_to_offset(cluster), fs.zero_cluster,
                         fs.bytes_per_cluster) ||
            !fat_set(cluster, FAT_EOC))
            return 0;
        if (is_valid_cluster(prev))
            fat_set(prev, cluster);

        if (fs.fsinfo_valid) {
            if (fs.free_count != FSI_UNKNOWN && fs.free_count > 0)
                fs.free_count--;
            fs.next_free = cluster + 1 <= fs.max_cluster ? cluster + 1 : 2;
            fsinfo_store();
        }
        return cluster;
    }
    return 0;
}

/* Releases every cluster in the chain starting at first, front to back. */
void free_chain(uint32_t first)
{
    uint32_t cluster = is_valid_cluster(first) ? first : 0;
    uint32_t steps = 0;

    while (cluster != 0 && steps++ < fs.data_clusters) {
        uint32_t next = chain_next(cluster);

        fat_set(cluster, FAT_FREE);
        if (fs.fsinfo_valid) {
            if (fs.free_count != FSI_UNKNOWN)
                fs.free_count++;
            if (!is_valid_cluster(fs.next_free) || cluster < fs.next_free)
                fs.next_free = cluster;
        }
        cluster = next;
    }
    fsinfo_store();
}
