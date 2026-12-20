#pragma once
#define MINIZ_EXPORT
// only reading of zip/jar files is needed (and LovyanGFX already brings its own deflate)
#ifndef MINIZ_NO_ARCHIVE_WRITING_APIS
#define MINIZ_NO_ARCHIVE_WRITING_APIS
#endif
#ifndef MINIZ_NO_DEFLATE_APIS
#define MINIZ_NO_DEFLATE_APIS
#endif
