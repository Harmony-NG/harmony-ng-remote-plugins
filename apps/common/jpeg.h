/* What the Roon, Lyrion and Spotify apps use of stb_image (public domain, github.com/nothings/stb): JPEG pictures of up to 256 px */
#ifndef JPEG_H
#define JPEG_H
#define STBI_ONLY_JPEG
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_THREAD_LOCALS
#define STBI_MAX_DIMENSIONS 256
#include "stb_image.h"
#endif
