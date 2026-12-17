/*
 * CuberZ go1 — установщик системы на физический диск (Windows, x64)
 *
 * Что делает:
 *   1. показывает список физических дисков;
 *   2. спрашивает номер диска и подтверждение YES;
 *   3. скачивает образ системы CuberZ-go1.img.gz с GitHub (WinHTTP);
 *   4. распаковывает его (zlib) и записывает на выбранный диск;
 *   5. сообщает об успехе.
 *
 * Запуск: от имени администратора (манифест требует повышение прав).
 * Аргумент командной строки: [URL образа]  — по умолчанию ссылка на релиз go1.
 */
#define _WIN32_WINNT 0x0601
#include <windows.h>
#include <winhttp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <zlib.h>

#define DEFAULT_URL L"https://github.com/smartpineapplesSPT/CuberZero-go1/releases/download/go1/CuberZ-go1.img.gz"
#define IMAGE_BYTES (256ULL * 1024ULL * 1024ULL)   /* размер распакованного образа */

static int is_admin(void)
{
    BOOL admin = FALSE;
    PSID sid = NULL;
    SID_IDENTIFIER_AUTHORITY nt = SECURITY_NT_AUTHORITY;
    if (AllocateAndInitializeSid(&nt, 2, SECURITY_BUILTIN_DOMAIN_RID,
                                 DOMAIN_ALIAS_RID_ADMINS, 0, 0, 0, 0, 0, 0, &sid)) {
        CheckTokenMembership(NULL, sid, &admin);
        FreeSid(sid);
    }
    return admin ? 1 : 0;
}

static unsigned long long disk_size(unsigned int n)
{
    char path[64];
    HANDLE h;
    GET_LENGTH_INFORMATION li;
    DWORD ret = 0;
    unsigned long long res = 0;

    sprintf(path, "\\\\.\\PhysicalDrive%u", n);
    h = CreateFileA(path, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE)
        return 0;
    if (DeviceIoControl(h, IOCTL_DISK_GET_LENGTH_INFO, NULL, 0, &li, sizeof(li), &ret, NULL))
        res = (unsigned long long)li.Length.QuadPart;
    CloseHandle(h);
    return res;
}

/* Отмонтировать/заблокировать тома на диске, чтобы Windows не держала его.
   Дескрипторы сохраняются до конца записи. */
static int lock_volumes(unsigned int disknum, HANDLE *keep, int maxkeep)
{
    int n = 0;
    char letter;
    for (letter = 'A'; letter <= 'Z' && n < maxkeep; letter++) {
        char path[16];
        HANDLE h;
        STORAGE_DEVICE_NUMBER sdn;
        DWORD ret = 0;
        int tries;

        sprintf(path, "\\\\.\\%c:", letter);
        h = CreateFileA(path, GENERIC_READ | GENERIC_WRITE,
                        FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (h == INVALID_HANDLE_VALUE)
            continue;
        if (!DeviceIoControl(h, IOCTL_STORAGE_GET_DEVICE_NUMBER, NULL, 0, &sdn, sizeof(sdn), &ret, NULL) ||
            sdn.DeviceType != FILE_DEVICE_DISK || sdn.DeviceNumber != disknum) {
            CloseHandle(h);
            continue;
        }
        for (tries = 0; tries < 20; tries++) {
            if (DeviceIoControl(h, FSCTL_LOCK_VOLUME, NULL, 0, NULL, 0, &ret, NULL))
                break;
            Sleep(200);
        }
        DeviceIoControl(h, FSCTL_DISMOUNT_VOLUME, NULL, 0, NULL, 0, &ret, NULL);
        keep[n++] = h;
    }
    return n;
}

static void fmt_mb(unsigned long long b, char *out, size_t n)
{
    if (b >= (1ULL << 30))
        _snprintf(out, n, "%.1f ГБ", (double)b / (1024.0 * 1024.0 * 1024.0));
    else
        _snprintf(out, n, "%llu МБ", b / (1024ULL * 1024ULL));
}

/* Скачать URL в файл dest (широкий путь). 1 = успех. */
static int download_file(const wchar_t *url, const wchar_t *dest)
{
    URL_COMPONENTS uc;
    wchar_t host[256], path[2048];
    HINTERNET hS = NULL, hC = NULL, hR = NULL;
    DWORD status = 0, len = sizeof(status);
    unsigned long long got = 0, total = 0;
    int ok = 0;
    FILE *f = NULL;
    char *buf = NULL;

    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host; uc.dwHostNameLength = 255;
    uc.lpszUrlPath = path; uc.dwUrlPathLength = 2047;
    if (!WinHttpCrackUrl(url, 0, 0, &uc)) {
        printf("Ошибка: неверный URL.\n");
        return 0;
    }

    hS = WinHttpOpen(L"CuberZ-go1-Setup/1.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
    if (!hS) { printf("Ошибка WinHTTP.\n"); return 0; }
    WinHttpSetTimeouts(hS, 15000, 15000, 60000, 60000);
    hC = WinHttpConnect(hS, host, uc.nPort, 0);
    if (!hC) { printf("Ошибка подключения.\n"); goto done; }
    hR = WinHttpOpenRequest(hC, L"GET", path, NULL, WINHTTP_NO_REFERER,
                            WINHTTP_DEFAULT_ACCEPT_TYPES,
                            uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (!hR) { printf("Ошибка запроса.\n"); goto done; }
    if (!WinHttpSendRequest(hR, WINHTTP_NO_ADDITIONAL_HEADERS, 0, NULL, 0, 0, 0) ||
        !WinHttpReceiveResponse(hR, NULL)) {
        printf("Ошибка: не удалось связаться с GitHub (код %lu).\n", GetLastError());
        goto done;
    }
    len = sizeof(status);
    WinHttpQueryHeaders(hR, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        NULL, &status, &len, NULL);
    if (status != 200) {
        printf("Ошибка: сервер вернул код %lu.\n", status);
        goto done;
    }
    len = sizeof(total);
    if (!WinHttpQueryHeaders(hR, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER64,
                             NULL, &total, &len, NULL))
        total = 0;

    f = _wfopen(dest, L"wb");
    if (!f) { printf("Ошибка: не удалось создать временный файл.\n"); goto done; }
    buf = (char *)malloc(1024 * 1024);
    if (!buf) { printf("Ошибка памяти.\n"); goto done; }

    printf("Скачивание образа системы");
    if (total) printf(" (%.0f МБ)", (double)total / 1048576.0);
    printf("...\n");

    for (;;) {
        DWORD n = 0;
        if (!WinHttpReadData(hR, buf, 1024 * 1024, &n)) {
            printf("\nОшибка чтения данных.\n");
            goto done;
        }
        if (n == 0)
            break;
        if (fwrite(buf, 1, n, f) != n) {
            printf("\nОшибка записи временного файла.\n");
            goto done;
        }
        got += n;
        if (total) {
            printf("\r  %llu / %llu МБ  (%d%%)   ", got / 1048576ULL, total / 1048576ULL,
                   (int)((double)got * 100.0 / (double)total));
        } else {
            printf("\r  %llu МБ   ", got / 1048576ULL);
        }
        fflush(stdout);
    }
    printf("\n");
    ok = 1;

done:
    if (buf) free(buf);
    if (f) fclose(f);
    if (hR) WinHttpCloseHandle(hR);
    if (hC) WinHttpCloseHandle(hC);
    if (hS) WinHttpCloseHandle(hS);
    return ok;
}

/* Распаковать .gz и записать на \\.\PhysicalDriveN */
static int write_image(unsigned int disknum, const wchar_t *gzpath)
{
    char path[64];
    HANDLE h;
    gzFile gz;
    char *buf;
    unsigned long long total = 0;
    int n, ok = 0;

    sprintf(path, "\\\\.\\PhysicalDrive%u", disknum);
    h = CreateFileA(path, GENERIC_READ | GENERIC_WRITE,
                    FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        printf("Ошибка: не удалось открыть диск %u (код %lu).\n", disknum, GetLastError());
        printf("Закройте все программы, использующие этот диск, и запустите установщик заново.\n");
        return 0;
    }
    gz = gzopen_w(gzpath, "rb");
    if (!gz) {
        printf("Ошибка: не удалось открыть скачанный образ.\n");
        CloseHandle(h);
        return 0;
    }
    buf = (char *)malloc(4 * 1024 * 1024);
    if (!buf) { gzclose(gz); CloseHandle(h); printf("Ошибка памяти.\n"); return 0; }

    printf("Запись образа на диск %u...\n", disknum);
    while ((n = gzread(gz, buf, 4 * 1024 * 1024)) > 0) {
        DWORD wr = 0;
        if (!WriteFile(h, buf, (DWORD)n, &wr, NULL) || wr != (DWORD)n) {
            printf("\nОшибка записи на диск (код %lu).\n", GetLastError());
            goto done;
        }
        total += wr;
        printf("\r  записано %llu / %llu МБ  (%d%%)   ", total / 1048576ULL,
               IMAGE_BYTES / 1048576ULL, (int)((double)total * 100.0 / (double)IMAGE_BYTES));
        fflush(stdout);
    }
    printf("\n");
    if (total != IMAGE_BYTES) {
        printf("Ошибка: размер записанного образа (%llu байт) не совпадает с ожидаемым (%llu).\n",
               total, IMAGE_BYTES);
        goto done;
    }
    FlushFileBuffers(h);
    ok = 1;

done:
    free(buf);
    gzclose(gz);
    CloseHandle(h);
    return ok;
}

int main(int argc, char **argv)
{
    wchar_t url[1024];
    wchar_t tmppath[MAX_PATH], tmpfile[MAX_PATH];
    unsigned int disknum = 0;
    int have_choice = 0, idx, i;
    int disks[32];
    unsigned long long sizes[32];
    int ndisks = 0;
    char line[128];
    HANDLE keep[64];
    int nkeep = 0;
    char szbuf[64];

    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);
    setvbuf(stdout, NULL, _IONBF, 0);

    printf("=========================================================\n");
    printf("         CuberZ go1  -  установщик системы на диск\n");
    printf("=========================================================\n\n");

    if (!is_admin()) {
        printf("Ошибка: установщик нужно запускать от имени администратора.\n");
        return 1;
    }

    wcscpy(url, DEFAULT_URL);
    if (argc > 1) {
        MultiByteToWideChar(CP_UTF8, 0, argv[1], -1, url, 1024);
    }

    printf("Физические диски:\n\n");
    for (i = 0; i < 32; i++) {
        unsigned long long s = disk_size((unsigned int)i);
        if (s == 0)
            continue;
        disks[ndisks] = i;
        sizes[ndisks] = s;
        fmt_mb(s, szbuf, sizeof(szbuf));
        printf("   [%d]  Диск %d  -  %s\n", ndisks + 1, i, szbuf);
        ndisks++;
    }
    if (ndisks == 0) {
        printf("Диски не найдены.\n");
        return 1;
    }
    printf("\n");

    while (!have_choice) {
        printf("Выберите номер диска для установки (или q для выхода): ");
        if (!fgets(line, sizeof(line), stdin))
            return 1;
        if (line[0] == 'q' || line[0] == 'Q')
            return 0;
        idx = atoi(line);
        if (idx >= 1 && idx <= ndisks) {
            disknum = (unsigned int)disks[idx - 1];
            have_choice = 1;
        } else {
            printf("Нет такого номера. Попробуйте снова.\n");
        }
    }

    fmt_mb(sizes[idx - 1], szbuf, sizeof(szbuf));
    printf("\nВыбран диск %u (%s).\n", disknum, szbuf);
    if (sizes[idx - 1] < IMAGE_BYTES) {
        printf("Ошибка: диск слишком мал (нужно не менее %llu МБ).\n", IMAGE_BYTES / 1048576ULL);
        return 1;
    }

    printf("\n!!! ВНИМАНИЕ: ВСЕ ДАННЫЕ НА ДИСКЕ %u БУДУТ УНИЧТОЖЕНЫ !!!\n", disknum);
    printf("Введите YES для продолжения: ");
    if (!fgets(line, sizeof(line), stdin))
        return 1;
    if (strncmp(line, "YES", 3) != 0) {
        printf("Установка отменена.\n");
        return 0;
    }
    printf("\n");

    GetTempPathW(MAX_PATH, tmppath);
    _snwprintf(tmpfile, MAX_PATH, L"%sCuberZ-go1.img.gz", tmppath);

    if (!download_file(url, tmpfile)) {
        printf("\nНе удалось скачать образ системы. Проверьте подключение к интернету.\n");
        _wremove(tmpfile);
        return 1;
    }

    nkeep = lock_volumes(disknum, keep, 64);
    if (!write_image(disknum, tmpfile)) {
        for (i = 0; i < nkeep; i++) CloseHandle(keep[i]);
        _wremove(tmpfile);
        printf("\nУстановка не удалась.\n");
        return 1;
    }
    for (i = 0; i < nkeep; i++) CloseHandle(keep[i]);
    _wremove(tmpfile);

    printf("\n=========================================================\n");
    printf("  Готово! Система CuberZ go1 установлена на диск %u.\n", disknum);
    printf("  Перезагрузите компьютер и загрузитесь с этого диска.\n");
    printf("=========================================================\n");
    printf("\nНажмите Enter для выхода...");
    fgets(line, sizeof(line), stdin);
    return 0;
}
