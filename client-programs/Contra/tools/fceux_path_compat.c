/* FCEUX 2.5 Qt passes a 2048-byte buffer to fortified realpath(), while
 * glibc requires PATH_MAX. Resolve into allocated storage and bounds-check
 * the copy. Same bounded workaround used by ../SpiRamTiles captures. */
#include <errno.h>
#include <stdlib.h>
#include <string.h>

char *__realpath_chk(const char *path, char *resolved, size_t capacity)
{
    char *result = realpath(path, NULL);
    if (!result || !resolved)
        return result;
    size_t length = strlen(result) + 1;
    if (length > capacity) {
        free(result);
        errno = ENAMETOOLONG;
        return NULL;
    }
    memcpy(resolved, result, length);
    free(result);
    return resolved;
}
