#include <stdio.h>
#include <zlib.h>
#define BLOAT_IMPLEMENTATION
#include "bloat.h"

#define SIZE 1024
#define COMP_SIZE 4

#define defer(x, err)                     \
do {                                      \
    _Generic((x),                         \
        arena_t *: arena_free,            \
        default: free                     \
    )(x);                                 \
    return (err);                         \
} while (0)

typedef struct {
    unsigned char *data;
    size_t count;
    size_t capacity;
} parse_t;

int parse_header(unsigned char *data)
{
    if (strncmp((const char *)data, "%PDF-1.", 7) == 0) {
        printf("Worked\n");
        return 0;
    }
    return -1;
}

// Returns the offset and in ERR returns 1;
long find_key_word(unsigned char *data, long size, const char *kw)
{
    long kw_size = strlen(kw);
    for(int i = 0; i < size - kw_size; ++i) {
        if(memcmp(data + i, kw, kw_size) == 0) {
            return i;
        }
    }
    return -1;
}

unsigned char *decompress(unsigned char *data, long size, long *out_size)
{
    z_stream strm= {0};
    inflateInit(&strm);

    strm.next_in = data;
    strm.avail_in = size;

    unsigned long cx_size = size * COMP_SIZE; // TODO: Use precise size
    unsigned char *out = malloc(cx_size); // TODO: Arena pass

    strm.next_out = out;
    strm.avail_out= cx_size;

    int ret = inflate(&strm, Z_FINISH);

    if (ret != Z_STREAM_END) {
        inflateEnd(&strm);
        printf("Could not decompress the data\n");
        defer(out, NULL);
    }

    *out_size = strm.total_out;
    inflateEnd(&strm);
    return out;
}

void dump_string(unsigned char *data, long size)
{
    for(int i = 0; i < (int)size; ++i) {
        if(data[i] == '(') {
            i++;
            // TODO: Quick little hack to so I don't parse utf16/utf8 chars yet
            while(i + 1 < (int)size && data[i] != ')') {
                if (i + 1 < size && data[i] == 0x00) {
                    i += 2;
                } else {
                    if (data[i] >= 32 && data[i] <= 126) putchar(data[i]);
                    i++;
                }
            }
            putchar('\n');
        }
    }
}

int main(void)
{
    const char *file = "file.pdf";
    FILE *f = fopen(file, "rb");
    if (!f) {
        printf("Could not read file %s\n", file);
        return 1;
    }

    arena_t *arena = arena_alloc();

    fseek(f, 0,SEEK_END);
    long size = ftell(f);
    rewind(f);

    unsigned char *data = arena_push(arena, size);
    fread(data, 1, size, f);

    if(parse_header(data) < 0) {
        defer(arena, 1);
    }

    long stream_pos = find_key_word(data, size, "stream");
    if (stream_pos < 0) {
        printf("Could not get the keyword stream");
        defer(arena, 1);
    }

    // NOTE: Stream contains 6 chars so offset by 6.
    stream_pos += 6;

    // TODO: Skip whitespace
    if(data[stream_pos] == '\n') stream_pos++;
    if(data[stream_pos] == '\r') stream_pos++;

    long endstream_pos = find_key_word(data, size, "endstream");
    if (endstream_pos < 0) {
        printf("Could not get the keyword stream");
        defer(arena, 1);
    }

    long stream_size = endstream_pos - stream_pos;
    unsigned char *stream_data = data + stream_pos;

    printf("Stream size in bytes: %ld\n", stream_size);

    long decom_size = {0};
    unsigned char *decom_data = decompress(stream_data, stream_size, &decom_size);
    if (!decom_data) {
        printf("Could not Decompress");
        defer(arena, 1);
    }

    printf("Decompressed size in bytes: %ld\n", decom_size);


    printf("-----------------------------\n");
    dump_string(decom_data, decom_size);
    printf("-----------------------------\n");

    defer(arena, 0);
    return 0;
}
