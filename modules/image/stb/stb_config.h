#pragma once

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_NO_STDIO
#define STBI_MALLOC(size)           allocate_decoder(size)
#define STBI_REALLOC(pointer, size) reallocate_decoder(pointer, size)
#define STBI_FREE(pointer)          release_block(pointer)

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#define STBI_WRITE_NO_STDIO
#define STBIW_MALLOC(size)           allocate_block(size)
#define STBIW_REALLOC(pointer, size) reallocate_block(pointer, size)
#define STBIW_FREE(pointer)          release_block(pointer)
