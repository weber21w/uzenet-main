/* Host-only compatibility for the installed old Linux FCEUX executable.
 * Its fceuWrapperInit passes a buffer smaller than PATH_MAX to realpath(),
 * causing glibc's fortified wrapper to abort even for short paths. Resolve
 * into an allocated buffer and check the actual length before copying.
 * Loaded only into the reference emulator process, never the AVR program.
 */
#define _XOPEN_SOURCE 700
#include <errno.h>
#include <stdlib.h>
#include <string.h>

char *__realpath_chk(const char *path, char *resolved, size_t capacity)
{
    char *temporary = realpath(path, NULL);
    if (!temporary || !resolved)
        return temporary;
    size_t length = strlen(temporary) + 1;
    if (length > capacity) {
        free(temporary);
        errno = ENAMETOOLONG;
        return NULL;
    }
    memcpy(resolved, temporary, length);
    free(temporary);
    return resolved;
}
