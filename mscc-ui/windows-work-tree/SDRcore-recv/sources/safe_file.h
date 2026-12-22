/*
 * Save a settings file in one step (2026-12-22): write <file>.tmp, then put it in place of the old
 * file. A power cut, a crash or a full disk during the save leaves the old file as it was; before,
 * the file was emptied first and could stay empty or cut off.
 *
 *     fp = Safe_open(path);  if (fp != NULL) { fprintf(fp, ...); Safe_close(fp, path); }
 *
 * Include after extern.h (log file, line_number). Same file in ms-sdr, sdrcore-recv, sdrcore-trans.
 */
#ifndef SAFE_FILE_H
#define SAFE_FILE_H

#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#endif

static FILE *Safe_open(const char *path) {
    char tmp[4200];

    snprintf(tmp, sizeof (tmp), "%s.tmp", path);
    return fopen(tmp, "w");
}

static int Safe_replace(const char *tmp, const char *path) {
#ifdef _WIN32
    int i;

    /* rename() does not replace on Windows, and replacing fails while another program reads the file */
    for (i = 0; i < 10; i++) {
        if (MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING))
            return 1;
        Sleep(20);
    }
    return 0;
#else
    return rename(tmp, path) == 0;
#endif
}

/* 1 = saved, 0 = failed (logged, the old file is still there). */
static int Safe_close(FILE *fp, const char *path) {
    char tmp[4200];
    int ok = !ferror(fp);

    snprintf(tmp, sizeof (tmp), "%s.tmp", path);
    if (fclose(fp) != 0)
        ok = 0;
    if (ok && Safe_replace(tmp, path))
        return 1;
    remove(tmp);
    if (G_fp_logfile != NULL)
        fprintf(G_fp_logfile, "[%d] Safe_close. Save FAILED, old file kept: %s\n", line_number++, path);
    return 0;
}

#endif
