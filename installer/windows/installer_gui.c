/*
 * CuberZ go1 — установщик системы на диск (Windows, x64, GUI)
 *
 * Окно: шапка CuberZ, список физических дисков (модель + размер),
 * прогресс-бар, кнопки «Обновить список», «Выход», «Установить».
 * По нажатию «Установить»: подтверждение -> скачивание образа с GitHub
 * (WinHTTP, редиректы включены) -> распаковка zlib (статически) -> запись на диск.
 *
 * Сборка: см. build.sh (zlib линкуется статически, без zlib1.dll).
 */
#define _WIN32_WINNT 0x0601
#define WINVER 0x0601
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <initguid.h>
#include <winioctl.h>
#include <setupapi.h>
#include <winhttp.h>
#include <commctrl.h>
#include <shellapi.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <stdarg.h>
#include <zlib.h>

#define DEFAULT_URL L"https://github.com/smartpineapplesSPT/CuberZero-go1/releases/download/go1/CuberZ-go1.img.gz"
#define IMAGE_BYTES (256ULL * 1024ULL * 1024ULL)

#define IDC_LIST        1001
#define IDC_BTN_INSTALL 1002
#define IDC_BTN_REFRESH 1003
#define IDC_BTN_EXIT    1004
#define IDC_PROGRESS    1005
#define IDC_STATUS      1006
#define IDC_NOTE        1007

#define WM_APP_PROGRESS (WM_APP + 1)   /* wParam = %, lParam = стадия */
#define WM_APP_DONE     (WM_APP + 2)   /* wParam = 1 успех / 0 ошибка */

#define ST_DOWNLOAD 1
#define ST_PREPARE  2
#define ST_WRITE    3

static HWND g_hwnd, g_list, g_progress, g_status, g_note, g_btnInstall, g_btnRefresh, g_btnExit;
static HFONT g_font, g_fontBold, g_fontSub, g_fontSmall;
static HBRUSH g_white;
static BOOL g_busy;
static int g_disk = -1;
static wchar_t g_url[1024];
static wchar_t g_err[512];
static unsigned long long g_got, g_total, g_written;
static unsigned long long g_disk_size;
static unsigned int g_disk_nums[32];
static unsigned long long g_disk_sizes[32];
static int g_ndisks;
static int collect_disks_setupapi(unsigned int *nums, unsigned long long *sizes, int max);
static unsigned long long disk_size(unsigned int n);
static void log_line(const char *fmt, ...);

static const wchar_t *W_TITLE   = L"CuberZ go1 — установка системы на диск (v1.2)";
static const wchar_t *W_SUB     = L"Установщик системы на диск  •  gZcore 7.3.9-0-lts  •  lZlayer";
static const wchar_t *W_SELECT  = L"Выберите диск, на который установить CuberZ go1:";
static const wchar_t *W_NOTE    = L"Внимание: все данные на выбранном диске будут удалены без возможности восстановления.";
static const wchar_t *W_IDLE    = L"Выберите диск и нажмите «Установить».";

static void set_status(const wchar_t *s) { SetWindowTextW(g_status, s); }
static void set_progress(int pct) { SendMessageW(g_progress, PBM_SETPOS, (WPARAM)pct, 0); }

static void fmt_size(unsigned long long b, wchar_t *out, int n)
{
    if (b >= (1ULL << 30))
        _snwprintf(out, n, L"%.1f ГБ", (double)b / (1024.0 * 1024.0 * 1024.0));
    else
        _snwprintf(out, n, L"%llu МБ", b / (1024ULL * 1024ULL));
}

static void log_line(const char *fmt, ...)
{
    wchar_t tmp[MAX_PATH], path[MAX_PATH];
    char buf[1024];
    va_list ap;
    FILE *f;
    DWORD n;

    GetTempPathW(MAX_PATH, tmp);
    _snwprintf(path, MAX_PATH, L"%scuberz-setup.log", tmp);
    va_start(ap, fmt);
    _vsnprintf(buf, sizeof(buf) - 2, fmt, ap);
    va_end(ap);
    n = (DWORD)strlen(buf);
    buf[n++] = '\n';
    f = _wfopen(path, L"ab");
    if (f) { fwrite(buf, 1, n, f); fclose(f); }
}

static HANDLE open_physical(unsigned int n, DWORD access)
{
    char path[64];
    sprintf(path, "\\\\.\\PhysicalDrive%u", n);
    return CreateFileA(path, access, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
}

static unsigned long long disk_size_h(HANDLE h)
{
    GET_LENGTH_INFORMATION li;
    BYTE gbuf[sizeof(DISK_GEOMETRY_EX) + 256];
    LARGE_INTEGER sz;
    DWORD ret = 0;

    if (DeviceIoControl(h, IOCTL_DISK_GET_LENGTH_INFO, NULL, 0, &li, sizeof(li), &ret, NULL))
        return (unsigned long long)li.Length.QuadPart;
    if (DeviceIoControl(h, IOCTL_DISK_GET_DRIVE_GEOMETRY_EX, NULL, 0, gbuf, sizeof(gbuf), &ret, NULL)) {
        DISK_GEOMETRY_EX *g = (DISK_GEOMETRY_EX *)gbuf;
        return (unsigned long long)g->DiskSize.QuadPart;
    }
    if (GetFileSizeEx(h, &sz))
        return (unsigned long long)sz.QuadPart;
    return 0;
}

static unsigned long long disk_size(unsigned int n)
{
    HANDLE h;
    unsigned long long res;

    h = open_physical(n, GENERIC_READ);
    if (h == INVALID_HANDLE_VALUE) {
        DWORD e1 = GetLastError();
        h = open_physical(n, 0);
        if (h == INVALID_HANDLE_VALUE) {
            log_line("PhysicalDrive%u: open failed (read err=%lu, noaccess err=%lu)", n, e1, GetLastError());
            return 0;
        }
    }
    res = disk_size_h(h);
    if (res == 0)
        log_line("PhysicalDrive%u: size query failed err=%lu", n, GetLastError());
    CloseHandle(h);
    return res;
}

static void disk_model(unsigned int n, wchar_t *out, int outn)
{
    HANDLE h;
    STORAGE_PROPERTY_QUERY q;
    BYTE buf[1024];
    DWORD ret = 0;

    wcsncpy(out, L"—", outn - 1);
    out[outn - 1] = 0;

    h = open_physical(n, GENERIC_READ);
    if (h == INVALID_HANDLE_VALUE)
        h = open_physical(n, 0);
    if (h == INVALID_HANDLE_VALUE)
        return;
    memset(&q, 0, sizeof(q));
    q.PropertyId = StorageDeviceProperty;
    q.QueryType = PropertyStandardQuery;
    if (DeviceIoControl(h, IOCTL_STORAGE_QUERY_PROPERTY, &q, sizeof(q), buf, sizeof(buf), &ret, NULL)) {
        STORAGE_DEVICE_DESCRIPTOR *d = (STORAGE_DEVICE_DESCRIPTOR *)buf;
        if (d->ProductIdOffset && d->ProductIdOffset < ret) {
            const char *p = (const char *)buf + d->ProductIdOffset;
            MultiByteToWideChar(CP_ACP, 0, p, -1, out, outn);
            out[outn - 1] = 0;
            {
                int len = (int)wcslen(out);
                while (len > 0 && (out[len - 1] == L' ' || out[len - 1] == L'\t'))
                    out[--len] = 0;
            }
        }
    }
    CloseHandle(h);
}

/* Если PhysicalDriveN недоступны — собираем номера дисков из томов */
static int collect_disks_from_volumes(unsigned int *nums, unsigned long long *sizes, int max)
{
    HANDLE fv;
    wchar_t vol[MAX_PATH + 1];
    int count = 0;

    fv = FindFirstVolumeW(vol, MAX_PATH);
    if (fv == INVALID_HANDLE_VALUE)
        return 0;
    do {
        HANDLE h = CreateFileW(vol, 0, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
        if (h != INVALID_HANDLE_VALUE) {
            BYTE buf[1024];
            DWORD ret = 0;
            if (DeviceIoControl(h, IOCTL_VOLUME_GET_VOLUME_DISK_EXTENTS, NULL, 0, buf, sizeof(buf), &ret, NULL)) {
                VOLUME_DISK_EXTENTS *ve = (VOLUME_DISK_EXTENTS *)buf;
                DWORD k;
                for (k = 0; k < ve->NumberOfDiskExtents; k++) {
                    unsigned int dn = ve->Extents[k].DiskNumber;
                    unsigned long long len = (unsigned long long)ve->Extents[k].ExtentLength.QuadPart;
                    int j, idx = -1;
                    for (j = 0; j < count; j++)
                        if (nums[j] == dn) { idx = j; break; }
                    if (idx < 0 && count < max) { idx = count++; nums[idx] = dn; sizes[idx] = 0; }
                    if (idx >= 0)
                        sizes[idx] += len;
                }
            }
            CloseHandle(h);
        }
    } while (FindNextVolumeW(fv, vol, MAX_PATH));
    FindVolumeClose(fv);
    return count;
}

static void refresh_disks(void)
{
    unsigned int i;
    int nd = 0;
    wchar_t st[256];

    SendMessageW(g_list, LB_RESETCONTENT, 0, 0);
    for (i = 0; i < 32 && nd < 32; i++) {
        unsigned long long s = disk_size(i);
        if (s == 0)
            continue;
        g_disk_nums[nd] = i;
        g_disk_sizes[nd] = s;
        nd++;
    }
    if (nd == 0) {
        nd = collect_disks_setupapi(g_disk_nums, g_disk_sizes, 32);
        log_line("setupapi fallback: %d disks", nd);
    }
    if (nd == 0) {
        nd = collect_disks_from_volumes(g_disk_nums, g_disk_sizes, 32);
        log_line("volume fallback: %d disks", nd);
    }
    g_ndisks = nd;
    log_line("refresh_disks: found %d", nd);

    for (i = 0; i < (unsigned int)nd; i++) {
        unsigned int dnum = g_disk_nums[i];
        unsigned long long s = g_disk_sizes[i];
        wchar_t model[256], sz[64], line[512];

        disk_model(dnum, model, 256);
        fmt_size(s, sz, 64);
        _snwprintf(line, 512, L"  Диск %u   —   %s   —   %s", dnum, model, sz);
        SendMessageW(g_list, LB_ADDSTRING, 0, (LPARAM)line);
    }
    if (nd > 0) {
        SendMessageW(g_list, LB_SETCURSEL, 0, 0);
        EnableWindow(g_btnInstall, TRUE);
        _snwprintf(st, 256, L"Найдено дисков: %d. Выберите диск и нажмите «Установить».", nd);
        set_status(st);
    } else {
        EnableWindow(g_btnInstall, FALSE);
        set_status(L"Диски не найдены (0). Запустите от имени администратора и нажмите «Обновить список». Диагностика: %TEMP%\\cuberz-setup.log");
    }
}

static int collect_disks_setupapi(unsigned int *nums, unsigned long long *sizes, int max)
{
    HDEVINFO hdev;
    SP_DEVICE_INTERFACE_DATA did;
    DWORD i;
    int count = 0;

    hdev = SetupDiGetClassDevsW(&GUID_DEVINTERFACE_DISK, NULL, NULL,
                                DIGCF_PRESENT | DIGCF_DEVICEINTERFACE);
    if (hdev == INVALID_HANDLE_VALUE) {
        log_line("setupapi: SetupDiGetClassDevs failed err=%lu", GetLastError());
        return 0;
    }
    for (i = 0; i < 128 && count < max; i++) {
        DWORD need = 0;
        SP_DEVICE_INTERFACE_DETAIL_DATA_W *det;

        did.cbSize = sizeof(did);
        if (!SetupDiEnumDeviceInterfaces(hdev, NULL, &GUID_DEVINTERFACE_DISK, i, &did))
            break;
        SetupDiGetDeviceInterfaceDetailW(hdev, &did, NULL, 0, &need, NULL);
        if (need == 0)
            continue;
        det = (SP_DEVICE_INTERFACE_DETAIL_DATA_W *)malloc(need);
        if (!det)
            continue;
        det->cbSize = sizeof(SP_DEVICE_INTERFACE_DETAIL_DATA_W);
        if (SetupDiGetDeviceInterfaceDetailW(hdev, &did, det, need, &need, NULL)) {
            HANDLE h = CreateFileW(det->DevicePath, 0, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                   NULL, OPEN_EXISTING, 0, NULL);
            if (h != INVALID_HANDLE_VALUE) {
                STORAGE_DEVICE_NUMBER sdn;
                DWORD ret = 0;
                if (DeviceIoControl(h, IOCTL_STORAGE_GET_DEVICE_NUMBER, NULL, 0, &sdn,
                                    sizeof(sdn), &ret, NULL)) {
                    unsigned int dn = sdn.DeviceNumber;
                    unsigned long long sz = disk_size_h(h);
                    int j, idx = -1;
                    for (j = 0; j < count; j++)
                        if (nums[j] == dn) { idx = j; break; }
                    if (idx < 0 && count < max) { idx = count++; nums[idx] = dn; sizes[idx] = 0; }
                    if (idx >= 0 && sz > sizes[idx])
                        sizes[idx] = sz;
                    log_line("setupapi: disk %u size=%llu", dn, sz);
                }
                CloseHandle(h);
            }
        }
        free(det);
    }
    SetupDiDestroyDeviceInfoList(hdev);
    return count;
}

/* Заблокировать/отмонтировать тома на диске, чтобы Windows не держала его */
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
        for (tries = 0; tries < 25; tries++) {
            if (DeviceIoControl(h, FSCTL_LOCK_VOLUME, NULL, 0, NULL, 0, &ret, NULL))
                break;
            Sleep(200);
        }
        DeviceIoControl(h, FSCTL_DISMOUNT_VOLUME, NULL, 0, NULL, 0, &ret, NULL);
        keep[n++] = h;
    }
    return n;
}

static int download_to(const wchar_t *dest)
{
    URL_COMPONENTS uc;
    wchar_t host[256], path[2048];
    HINTERNET hS = NULL, hC = NULL, hR = NULL;
    DWORD status = 0, len = sizeof(status), policy;
    unsigned long long total = 0;
    int ok = 0;
    FILE *f = NULL;
    char *buf = NULL;
    DWORD n = 0;

    memset(&uc, 0, sizeof(uc));
    uc.dwStructSize = sizeof(uc);
    uc.lpszHostName = host; uc.dwHostNameLength = 255;
    uc.lpszUrlPath = path; uc.dwUrlPathLength = 2047;
    if (!WinHttpCrackUrl(g_url, 0, 0, &uc)) {
        wcsncpy(g_err, L"Неверный URL образа системы.", 512);
        return 0;
    }

    hS = WinHttpOpen(L"CuberZ-go1-Setup/2.0", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                     WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
    if (!hS)
        hS = WinHttpOpen(L"CuberZ-go1-Setup/2.0", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
    if (!hS) { wcsncpy(g_err, L"Ошибка инициализации WinHTTP.", 512); return 0; }
    WinHttpSetTimeouts(hS, 15000, 15000, 60000, 60000);

    hC = WinHttpConnect(hS, host, uc.nPort, 0);
    if (!hC) { wcsncpy(g_err, L"Не удалось подключиться к серверу.", 512); goto done; }

    hR = WinHttpOpenRequest(hC, L"GET", path, NULL, WINHTTP_NO_REFERER,
                            WINHTTP_DEFAULT_ACCEPT_TYPES,
                            uc.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0);
    if (!hR) { wcsncpy(g_err, L"Не удалось создать HTTP-запрос.", 512); goto done; }

    /* GitHub отдаёт редирект (302) на objects.githubusercontent.com */
    policy = WINHTTP_OPTION_REDIRECT_POLICY_ALWAYS;
    WinHttpSetOption(hR, WINHTTP_OPTION_REDIRECT_POLICY, &policy, sizeof(policy));

    if (!WinHttpSendRequest(hR, WINHTTP_NO_ADDITIONAL_HEADERS, 0, NULL, 0, 0, 0) ||
        !WinHttpReceiveResponse(hR, NULL)) {
        _snwprintf(g_err, 512, L"Не удалось связаться с GitHub (код %lu). Проверьте интернет.",
                   GetLastError());
        goto done;
    }
    len = sizeof(status);
    WinHttpQueryHeaders(hR, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                        NULL, &status, &len, NULL);
    if (status != 200) {
        _snwprintf(g_err, 512, L"Сервер вернул код %lu вместо 200.", status);
        goto done;
    }
    len = sizeof(total);
    if (!WinHttpQueryHeaders(hR, WINHTTP_QUERY_CONTENT_LENGTH | WINHTTP_QUERY_FLAG_NUMBER64,
                             NULL, &total, &len, NULL))
        total = 0;
    g_total = total;
    g_got = 0;

    f = _wfopen(dest, L"wb");
    if (!f) { wcsncpy(g_err, L"Не удалось создать временный файл.", 512); goto done; }
    buf = (char *)malloc(1024 * 1024);
    if (!buf) { wcsncpy(g_err, L"Не хватает памяти.", 512); goto done; }

    for (;;) {
        n = 0;
        if (!WinHttpReadData(hR, buf, 1024 * 1024, &n)) {
            wcsncpy(g_err, L"Ошибка чтения данных из сети.", 512);
            goto done;
        }
        if (n == 0)
            break;
        if (fwrite(buf, 1, n, f) != n) {
            wcsncpy(g_err, L"Ошибка записи временного файла (нет места на диске C:?).", 512);
            goto done;
        }
        g_got += n;
        PostMessageW(g_hwnd, WM_APP_PROGRESS,
                     (WPARAM)(total ? (int)((double)g_got * 100.0 / (double)total) : 0),
                     ST_DOWNLOAD);
    }
    ok = 1;

done:
    if (buf) free(buf);
    if (f) fclose(f);
    if (hR) WinHttpCloseHandle(hR);
    if (hC) WinHttpCloseHandle(hC);
    if (hS) WinHttpCloseHandle(hS);
    return ok;
}

static int write_disk(unsigned int disknum, const wchar_t *gzpath)
{
    char path[64];
    HANDLE h;
    gzFile gz;
    char *buf;
    int n, ok = 0;

    sprintf(path, "\\\\.\\PhysicalDrive%u", disknum);
    h = CreateFileA(path, GENERIC_READ | GENERIC_WRITE,
                    FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        _snwprintf(g_err, 512,
                   L"Не удалось открыть диск %u (код %lu). Закройте программы, использующие диск, "
                   L"и запустите установщик снова.", disknum, GetLastError());
        return 0;
    }
    gz = gzopen_w(gzpath, "rb");
    if (!gz) {
        wcsncpy(g_err, L"Не удалось открыть скачанный образ.", 512);
        CloseHandle(h);
        return 0;
    }
    buf = (char *)malloc(4 * 1024 * 1024);
    if (!buf) { gzclose(gz); CloseHandle(h); wcsncpy(g_err, L"Не хватает памяти.", 512); return 0; }

    g_written = 0;
    while ((n = gzread(gz, buf, 4 * 1024 * 1024)) > 0) {
        DWORD wr = 0;
        if (!WriteFile(h, buf, (DWORD)n, &wr, NULL) || wr != (DWORD)n) {
            _snwprintf(g_err, 512, L"Ошибка записи на диск (код %lu).", GetLastError());
            goto done;
        }
        g_written += wr;
        PostMessageW(g_hwnd, WM_APP_PROGRESS, (WPARAM)(int)(g_written * 100ULL / IMAGE_BYTES), ST_WRITE);
    }
    if (g_written != IMAGE_BYTES) {
        _snwprintf(g_err, 512, L"Размер образа (%llu байт) не совпал с ожидаемым (%llu байт).",
                   g_written, IMAGE_BYTES);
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

static DWORD WINAPI worker_proc(LPVOID p)
{
    wchar_t tdir[MAX_PATH], tmp[MAX_PATH];
    HANDLE keep[64];
    int nk, i;

    (void)p;
    g_err[0] = 0;
    GetTempPathW(MAX_PATH, tdir);
    _snwprintf(tmp, MAX_PATH, L"%sCuberZ-go1.img.gz", tdir);

    if (!download_to(tmp)) {
        _wremove(tmp);
        PostMessageW(g_hwnd, WM_APP_DONE, 0, 0);
        return 0;
    }
    PostMessageW(g_hwnd, WM_APP_PROGRESS, 0, ST_PREPARE);
    nk = lock_volumes((unsigned int)g_disk, keep, 64);
    if (!write_disk((unsigned int)g_disk, tmp)) {
        for (i = 0; i < nk; i++) CloseHandle(keep[i]);
        _wremove(tmp);
        PostMessageW(g_hwnd, WM_APP_DONE, 0, 0);
        return 0;
    }
    for (i = 0; i < nk; i++) CloseHandle(keep[i]);
    _wremove(tmp);
    PostMessageW(g_hwnd, WM_APP_DONE, 1, 0);
    return 0;
}

static void start_install(void)
{
    int sel = (int)SendMessageW(g_list, LB_GETCURSEL, 0, 0);
    unsigned int disknum;
    unsigned long long sz;
    wchar_t msg[1024], szbuf[64];

    if (sel < 0 || sel >= g_ndisks) {
        MessageBoxW(g_hwnd, L"Сначала выберите диск в списке.", L"CuberZ go1", MB_ICONINFORMATION);
        return;
    }
    disknum = g_disk_nums[sel];
    sz = g_disk_sizes[sel];
    if (sz == 0)
        sz = disk_size(disknum);

    if (sz < IMAGE_BYTES) {
        fmt_size(sz, szbuf, 64);
        _snwprintf(msg, 1024, L"Диск %u слишком мал (%s). Нужно не менее 256 МБ.", disknum, szbuf);
        MessageBoxW(g_hwnd, msg, L"CuberZ go1", MB_ICONERROR);
        return;
    }

    fmt_size(sz, szbuf, 64);
    _snwprintf(msg, 1024,
               L"Установить CuberZ go1 на диск %u (%s)?\n\n"
               L"ВСЕ ДАННЫЕ НА ЭТОМ ДИСКЕ БУДУТ УНИЧТОЖЕНЫ БЕЗ ВОЗМОЖНОСТИ ВОССТАНОВЛЕНИЯ.\n\n"
               L"Продолжить установку?",
               disknum, szbuf);
    if (MessageBoxW(g_hwnd, msg, L"Подтверждение установки",
                    MB_ICONWARNING | MB_YESNO | MB_DEFBUTTON2) != IDYES)
        return;

    g_disk = (int)disknum;
    g_disk_size = sz;
    g_busy = TRUE;
    EnableWindow(g_btnInstall, FALSE);
    EnableWindow(g_btnRefresh, FALSE);
    EnableWindow(g_btnExit, FALSE);
    EnableWindow(g_list, FALSE);
    set_progress(0);
    set_status(L"Подключение к GitHub…");

    if (!CreateThread(NULL, 0, worker_proc, NULL, 0, NULL)) {
        g_busy = FALSE;
        EnableWindow(g_btnInstall, TRUE);
        EnableWindow(g_btnRefresh, TRUE);
        EnableWindow(g_btnExit, TRUE);
        EnableWindow(g_list, TRUE);
        MessageBoxW(g_hwnd, L"Не удалось запустить поток установки.", L"CuberZ go1", MB_ICONERROR);
    }
}

static void finish_install(BOOL ok)
{
    wchar_t msg[1024];
    g_busy = FALSE;
    EnableWindow(g_btnInstall, TRUE);
    EnableWindow(g_btnRefresh, TRUE);
    EnableWindow(g_btnExit, TRUE);
    EnableWindow(g_list, TRUE);

    if (ok) {
        set_progress(100);
        set_status(L"Готово! Система CuberZ go1 установлена.");
        _snwprintf(msg, 1024,
                   L"Готово! Система CuberZ go1 установлена на диск %d.\n\n"
                   L"Перезагрузите компьютер и загрузитесь с этого диска.\n"
                   L"На экране входа CuberZ go1 просто нажмите «Вход».", g_disk);
        MessageBoxW(g_hwnd, msg, L"CuberZ go1 — установка завершена", MB_ICONINFORMATION);
    } else {
        set_status(L"Ошибка установки.");
        MessageBoxW(g_hwnd, g_err[0] ? g_err : L"Установка не удалась.", L"CuberZ go1 — ошибка",
                    MB_ICONERROR);
        set_status(W_IDLE);
    }
}

static void paint_header(HDC hdc, RECT *rc)
{
    TRIVERTEX v[2];
    GRADIENT_RECT gr;
    RECT r = *rc;
    wchar_t right[128];

    r.bottom = 88;
    v[0].x = r.left; v[0].y = r.top;
    v[0].Red = 0x0000; v[0].Green = 0x5858; v[0].Blue = 0x5858; v[0].Alpha = 0;   /* #005858 */
    v[1].x = r.right; v[1].y = r.bottom;
    v[1].Red = 0x0000; v[1].Green = 0x8a8a; v[1].Blue = 0x8a8a; v[1].Alpha = 0;   /* #008a8a */
    gr.UpperLeft = 0; gr.LowerRight = 1;
    GradientFill(hdc, v, 2, &gr, 1, GRADIENT_FILL_RECT_H);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 255, 255));
    {
        RECT t;
        t.left = 24; t.top = 14; t.right = r.right - 24; t.bottom = 50;
        SelectObject(hdc, g_fontBold);
        DrawTextW(hdc, L"CuberZ go1", -1, &t, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

        t.left = 24; t.top = 50; t.bottom = 76; t.right = r.right - 24;
        SelectObject(hdc, g_fontSub);
        DrawTextW(hdc, W_SUB, -1, &t, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);

        _snwprintf(right, 128, L"v1.2  •  go1  •  образ 256 МБ");
        t.left = r.right - 260; t.right = r.right - 24; t.top = 16; t.bottom = 40;
        SelectObject(hdc, g_fontSmall);
        DrawTextW(hdc, right, -1, &t, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    }
}

static LRESULT CALLBACK wnd_proc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        HINSTANCE hi = ((LPCREATESTRUCTW)lp)->hInstance;
        HDC hdc = GetDC(hwnd);
        int dpi = GetDeviceCaps(hdc, LOGPIXELSY);
        ReleaseDC(hwnd, hdc);

        g_hwnd = hwnd;
        g_white = CreateSolidBrush(RGB(255, 255, 255));
        g_font = CreateFontW(-MulDiv(9, dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        g_fontBold = CreateFontW(-MulDiv(20, dpi, 72), 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
                                 OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                 DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        g_fontSub = CreateFontW(-MulDiv(9, dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                                OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
        g_fontSmall = CreateFontW(-MulDiv(8, dpi, 72), 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                                  OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                                  DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");

        g_note = CreateWindowExW(0, L"STATIC", W_NOTE, WS_CHILD | WS_VISIBLE | SS_LEFT,
                                 24, 322, 612, 20, hwnd, (HMENU)IDC_NOTE, hi, NULL);
        g_list = CreateWindowExW(WS_EX_CLIENTEDGE, L"LISTBOX", L"",
                                 WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL |
                                 LBS_NOTIFY | LBS_NOINTEGRALHEIGHT,
                                 24, 114, 612, 196, hwnd, (HMENU)IDC_LIST, hi, NULL);
        g_progress = CreateWindowExW(0, PROGRESS_CLASSW, L"",
                                     WS_CHILD | WS_VISIBLE, 24, 350, 612, 22, hwnd,
                                     (HMENU)IDC_PROGRESS, hi, NULL);
        g_status = CreateWindowExW(0, L"STATIC", W_IDLE, WS_CHILD | WS_VISIBLE | SS_LEFT,
                                   24, 378, 612, 22, hwnd, (HMENU)IDC_STATUS, hi, NULL);
        g_btnRefresh = CreateWindowExW(0, L"BUTTON", L"Обновить список",
                                       WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                       24, 420, 150, 34, hwnd, (HMENU)IDC_BTN_REFRESH, hi, NULL);
        g_btnExit = CreateWindowExW(0, L"BUTTON", L"Выход",
                                    WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                    384, 420, 110, 34, hwnd, (HMENU)IDC_BTN_EXIT, hi, NULL);
        g_btnInstall = CreateWindowExW(0, L"BUTTON", L"Установить",
                                       WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                                       504, 420, 132, 34, hwnd, (HMENU)IDC_BTN_INSTALL, hi, NULL);

        SendMessageW(g_list, WM_SETFONT, (WPARAM)g_font, TRUE);
        SendMessageW(g_note, WM_SETFONT, (WPARAM)g_fontSmall, TRUE);
        SendMessageW(g_status, WM_SETFONT, (WPARAM)g_font, TRUE);
        SendMessageW(g_btnRefresh, WM_SETFONT, (WPARAM)g_font, TRUE);
        SendMessageW(g_btnExit, WM_SETFONT, (WPARAM)g_font, TRUE);
        SendMessageW(g_btnInstall, WM_SETFONT, (WPARAM)g_font, TRUE);

        SendMessageW(g_progress, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
        refresh_disks();
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        {
            RECT below = rc;
            below.top = 88;
            FillRect(hdc, &below, g_white);
        }
        paint_header(hdc, &rc);
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, RGB(40, 40, 40));
        SelectObject(hdc, g_font);
        {
            RECT t = { 24, 94, 636, 114 };
            DrawTextW(hdc, W_SELECT, -1, &t, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wp;
        HWND ctl = (HWND)lp;
        SetBkColor(hdc, RGB(255, 255, 255));
        if (ctl == g_note)
            SetTextColor(hdc, RGB(176, 32, 32));
        else if (ctl == g_status)
            SetTextColor(hdc, RGB(40, 40, 40));
        return (LRESULT)g_white;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == IDC_BTN_EXIT) {
            if (!g_busy)
                DestroyWindow(hwnd);
        } else if (id == IDC_BTN_REFRESH) {
            if (!g_busy) {
                refresh_disks();
                set_progress(0);
                set_status(W_IDLE);
            }
        } else if (id == IDC_BTN_INSTALL) {
            if (!g_busy)
                start_install();
        } else if (id == IDC_LIST && HIWORD(wp) == LBN_DBLCLK) {
            if (!g_busy)
                start_install();
        }
        return 0;
    }
    case WM_NOTIFY: {
        NMHDR *nm = (NMHDR *)lp;
        if (nm->idFrom == IDC_LIST && nm->code == NM_DBLCLK && !g_busy)
            start_install();
        return 0;
    }
    case WM_APP_PROGRESS: {
        int pct = (int)wp, stage = (int)lp;
        wchar_t s[256];
        set_progress(pct);
        if (stage == ST_DOWNLOAD) {
            if (g_total)
                _snwprintf(s, 256, L"Скачивание образа системы… %d%%  (%llu / %llu МБ)",
                           pct, g_got / 1048576ULL, g_total / 1048576ULL);
            else
                _snwprintf(s, 256, L"Скачивание образа системы… %llu МБ", g_got / 1048576ULL);
            set_status(s);
        } else if (stage == ST_PREPARE) {
            set_progress(0);
            set_status(L"Подготовка диска…");
        } else if (stage == ST_WRITE) {
            _snwprintf(s, 256, L"Запись образа на диск… %d%%  (%llu / %llu МБ)",
                       pct, g_written / 1048576ULL, IMAGE_BYTES / 1048576ULL);
            set_status(s);
        }
        return 0;
    }
    case WM_APP_DONE:
        finish_install((BOOL)wp);
        return 0;
    case WM_CLOSE:
        if (!g_busy)
            DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE hPrev, PWSTR cmd, int show)
{
    WNDCLASSEXW wc;
    HWND hwnd;
    MSG msg;
    RECT rc;
    INITCOMMONCONTROLSEX icc;
    int argc = 0;
    wchar_t **argv;

    (void)hPrev; (void)cmd; (void)show;

    wcscpy(g_url, DEFAULT_URL);
    argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv && argc > 1 && argv[1][0]) {
        wcsncpy(g_url, argv[1], 1023);
        g_url[1023] = 0;
    }
    if (argv) LocalFree(argv);

    SetProcessDPIAware();
    log_line("--- CuberZ go1 setup start ---");

    icc.dwSize = sizeof(icc);
    icc.dwICC = ICC_PROGRESS_CLASS | ICC_STANDARD_CLASSES;
    InitCommonControlsEx(&icc);

    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = wnd_proc;
    wc.hInstance = hInst;
    wc.hIcon = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    wc.hIconSm = LoadIconW(hInst, MAKEINTRESOURCEW(1));
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"CuberZGo1Setup";
    wc.style = CS_HREDRAW | CS_VREDRAW;
    if (!RegisterClassExW(&wc))
        return 1;

    rc.left = 0; rc.top = 0; rc.right = 660; rc.bottom = 476;
    AdjustWindowRectEx(&rc, WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN, FALSE, 0);

    hwnd = CreateWindowExW(0, wc.lpszClassName, W_TITLE,
                           WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_VISIBLE | WS_CLIPCHILDREN,
                           CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top,
                           NULL, NULL, hInst, NULL);
    if (!hwnd)
        return 1;

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessageW(hwnd, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    return 0;
}
