/*
 * file_io.c - copies file contents in and out of the data region, following
 * (and when writing, extending) the file's cluster chain in the FAT.
 */

#include "file_io.h"

/*
 * Reads up to len bytes starting at byte offset of the file into buf.
 * Returns the number of bytes actually read.
 */
uint32_t file_read_data(uint32_t first_cluster, uint32_t offset, uint8_t *buf,
                        uint32_t len)
{
    uint32_t bpc = fs.bytes_per_cluster;
    uint32_t cluster = chain_nth(first_cluster, offset / bpc);
    uint32_t in_cluster = offset % bpc;
    uint32_t done = 0;

    while (done < len && cluster != 0) {
        uint32_t chunk = bpc - in_cluster;

        if (chunk > len - done)
            chunk = len - done;
        if (!read_bytes(cluster_to_offset(cluster) + in_cluster, buf + done, chunk))
            break;
        done += chunk;
        in_cluster = 0;
        cluster = chain_next(cluster);
    }
    return done;
}

/* Returns the next cluster of the chain, allocating and linking one if needed. */
static uint32_t next_or_alloc(uint32_t cluster)
{
    uint32_t next = chain_next(cluster);

    return next != 0 ? next : alloc_cluster(cluster);
}

/*
 * Writes len bytes at byte offset of the file. If the file has no clusters
 * yet (*first_cluster == 0) the first one is allocated and stored back.
 * Returns the number of bytes written (less than len only if the disk fills).
 */
uint32_t file_write_data(uint32_t *first_cluster, uint32_t offset, const uint8_t *data,
                         uint32_t len)
{
    uint32_t bpc = fs.bytes_per_cluster;
    uint32_t in_cluster = offset % bpc;
    uint32_t cluster;
    uint32_t done = 0;

    if (len == 0)
        return 0;
    if (!is_valid_cluster(*first_cluster)) {
        *first_cluster = alloc_cluster(0);
        if (*first_cluster == 0)
            return 0;
    }

    /* Walk (and grow) the chain to the cluster holding offset. */
    cluster = *first_cluster;
    for (uint32_t i = 0; i < offset / bpc && cluster != 0; i++)
        cluster = next_or_alloc(cluster);

    while (cluster != 0) {
        uint32_t chunk = bpc - in_cluster;

        if (chunk > len - done)
            chunk = len - done;
        if (!write_bytes(cluster_to_offset(cluster) + in_cluster, data + done, chunk))
            break;
        done += chunk;
        in_cluster = 0;
        if (done == len)
            break;
        cluster = next_or_alloc(cluster);
    }
    return done;
}
