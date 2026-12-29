/* The CRC of the files the game reads, written apart from the game's own so that a mistake there shows. */
#ifndef CRC32_H
#define CRC32_H

static inline unsigned crc32(const void *data, unsigned count)
{
    const unsigned char *byte = data;
    unsigned crc              = ~0u;
    while (count--) {
        crc ^= *byte++;
        for (int bit = 0; bit < 8; bit++)
            crc = crc >> 1 ^ (0xedb88320u & -(crc & 1));
    }
    return ~crc;
}
#endif
