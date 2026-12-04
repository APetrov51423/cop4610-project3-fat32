#pragma once

/*
 * file_io.h - reading and writing a file's bytes across its cluster chain.
 */

#include "fat32.h"

uint32_t file_read_data(uint32_t first_cluster, uint32_t offset, uint8_t *buf,
                        uint32_t len);
uint32_t file_write_data(uint32_t *first_cluster, uint32_t offset, const uint8_t *data,
                         uint32_t len);
