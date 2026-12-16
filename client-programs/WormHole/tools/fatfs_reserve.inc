/* Demo-local FatFs R0.09b extension. Single foreground owner, tiny buffer,
 * fixed 512-byte sectors. Call only on a newly created, empty writable file.
 * Reserve clusters without extending the logical file size or reading data.
 * On any failure the caller discards this new receive file. */
#if _FS_READONLY || !_FS_TINY || _MAX_SS != 512 || _FS_REENTRANT || _USE_LFN || _FS_LOCK
#error Unsupported configuration for the demo-local receive allocator
#endif
FRESULT __attribute__((noinline)) uw_f_reserve(FIL *fp, DWORD size)
{
    FATFS *fs = fp->fs;
    DWORD cl, run = 0, need, value;
    FRESULT res = validate(fp);
    if (res != FR_OK) return res;
    if (!(fp->flag & FA_WRITE) || fp->sclust || fp->fsize || fp->fptr)
        return FR_DENIED;
    if (!size) return FR_OK;
    need = ((size - 1) / 512) / fs->csize + 1;
    /* Search first: insufficient contiguous space changes no FAT entries. */
    for (cl = 2; cl < fs->n_fatent; ++cl) {
        value = get_fat(fs, cl);
        if (value == 0xFFFFFFFF) return FR_DISK_ERR;
        if (value == 1) return FR_INT_ERR;
        run = value ? 0 : run + 1;
        if (run == need) break;
    }
    if (run != need) return FR_DENIED;
    fs->last_clust = cl;
    /* Link backwards. Every successfully allocated cluster remains reachable
     * from fp->sclust, including if a subsequent FAT write fails. */
    do {
        res = put_fat(fs, cl, fp->sclust ? fp->sclust : 0x0FFFFFFF);
        if (res != FR_OK) return res;
        fp->sclust = cl--;
        fp->flag |= FA__WRITTEN;
        if (fs->free_clust != 0xFFFFFFFF) --fs->free_clust;
        fs->fsi_flag = 1;
    } while (--need);
    /* Commit the reservation before any Transit file record is consumed. */
    return f_sync(fp);
}

/* Discard only a receive destination opened with FA_CREATE_NEW. This narrow
 * SFN-only operation avoids linking FatFs's directory deletion machinery.
 * Flush the deleted entry before freeing its chain; never close/sync fp after
 * this operation, even if the card reports an error. */
FRESULT uw_f_discard_receive(FIL *fp)
{
    FATFS *fs = fp->fs;
    FRESULT res = validate(fp);
    if (res != FR_OK) return res;
    res = move_window(fs, fp->dir_sect);
    if (res == FR_OK) {
        fp->dir_ptr[DIR_Name] = 0xE5;
        fs->wflag = 1;
        res = sync_fs(fs);
        if (res == FR_OK && fp->sclust) res = remove_chain(fs, fp->sclust);
        if (res == FR_OK) res = sync_fs(fs);
    }
    fp->fs = 0;
    return res;
}
