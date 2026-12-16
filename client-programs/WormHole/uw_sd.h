#ifndef UW_SD_H
#define UW_SD_H
#include "fatfs/ff.h"
/* FR_DENIED: no contiguous run fits, or file is not empty and writable.
 * On failure discard the newly created file to release any allocation. */
FRESULT uw_f_reserve(FIL *fp, DWORD size);
/* Only for this transfer's FA_CREATE_NEW destination; invalidates fp. */
FRESULT uw_f_discard_receive(FIL *fp);
#endif
