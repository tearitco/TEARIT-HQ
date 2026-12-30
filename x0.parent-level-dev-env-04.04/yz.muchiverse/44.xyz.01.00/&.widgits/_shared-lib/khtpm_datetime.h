/* khtpm_datetime.h - the date and time as the LyfeDesk top bar writes it. One formatter for every window that shows the time, so they read the same.
 * lang is the `datetime_lang` key of #.desktop/livedesk_taskbar.pdl: "zh" (default) = 2026年12月29日 星期二 13:12, anything else = 2026-12-29 13:12 Tue.
 * Include after <stdio.h>, <string.h>, <time.h>. */
#ifndef KHTPM_DATETIME_H
#define KHTPM_DATETIME_H
static void format_datetime(char *out, size_t out_sz, const char *lang) {
    time_t now = time(NULL);
    struct tm *tm_info = localtime(&now);
    if (!tm_info) { snprintf(out, out_sz, "??:??"); return; }

    if (lang && strcmp(lang, "zh") == 0) {
        static const char *zh_wday[] = { "\xe6\x97\xa5", "\xe4\xb8\x80", "\xe4\xba\x8c", "\xe4\xb8\x89", "\xe5\x9b\x9b", "\xe4\xba\x94", "\xe5\x85\xad" };
        snprintf(out, out_sz, "%04d\xe5\xb9\xb4%02d\xe6\x9c\x88%02d\xe6\x97\xa5 \xe6\x98\x9f\xe6\x9c\x9f%s %02d:%02d",
                 tm_info->tm_year + 1900, tm_info->tm_mon + 1, tm_info->tm_mday,
                 zh_wday[tm_info->tm_wday], tm_info->tm_hour, tm_info->tm_min);
    } else {
        strftime(out, out_sz, "%Y-%m-%d %H:%M %a", tm_info);
    }
}
#endif
