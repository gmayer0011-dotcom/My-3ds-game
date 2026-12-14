#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <malloc.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include "qrcode.h"

#define SOC_ALIGN 0x1000
#define SOC_BUFFERSIZE 0x100000

static void drawQR(const char* url) {
    QRCode qr;
    uint8_t data[qrcode_getBufferSize(3)];
    qrcode_initText(&qr, data, 3, ECC_LOW, url);
    u16 w, h;
    u8* fb = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, &w, &h);
    memset(fb, 255, 240 * 320 * 3);
    int scale = 6;
    int size = qr.size * scale;
    int left = (320 - size) / 2;
    int top = (240 - size) / 2;
    for (int y = 0; y < qr.size; y++) {
        for (int x = 0; x < qr.size; x++) {
            if (!qrcode_getModule(&qr, x, y)) continue;
            for (int dy = 0; dy < scale; dy++) {
                for (int dx = 0; dx < scale; dx++) {
                    int sx = top + y * scale + dy;
                    int sy = left + x * scale + dx;
                    int pos = (sy * 240 + (239 - sx)) * 3;
                    fb[pos] = 0; fb[pos + 1] = 0; fb[pos + 2] = 0;
                }
            }
        }
    }
}

static void urldecode(char* s) {
    char* o = s;
    while (*s) {
        if (*s == '%' && s[1] && s[2]) {
            char hex[3] = { s[1], s[2], 0 };
            *o++ = (char)strtol(hex, NULL, 16);
            s += 3;
        } else if (*s == '+') { *o++ = ' '; s++; }
        else *o++ = *s++;
    }
    *o = 0;
}

static void sendAll(int c, const char* d, int n) {
    while (n > 0) {
        int r = send(c, d, n, 0);
        if (r <= 0) return;
        d += r; n -= r;
    }
}

static void sendText(int c, const char* status, const char* type, const char* body) {
    char head[256];
    snprintf(head, sizeof(head),
        "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %d\r\nConnection: close\r\n\r\n",
        status, type, (int)strlen(body));
    sendAll(c, head, strlen(head));
    sendAll(c, body, strlen(body));
}

static void sendListing(int c, const char* path) {
    char fs[512];
    snprintf(fs, sizeof(fs), "sdmc:%s", path);
    DIR* d = opendir(fs);
    if (!d) { sendText(c, "404 Not Found", "text/html", "<h1>Not found</h1>"); return; }

    char* html = (char*)malloc(65536);
    int n = snprintf(html, 65536,
        "<html><head><meta name='viewport' content='width=device-width'></head>"
        "<body style='font-family:sans-serif'><h2>3DS SD: %s</h2>", path);
    if (strcmp(path, "/") != 0) {
        n += snprintf(html + n, 65536 - n, "<p><a href='javascript:history.back()'>Back</a></p>");
    }
    struct dirent* e;
    while ((e = readdir(d)) != NULL && n < 64000) {
        char full[768];
        snprintf(full, sizeof(full), "%s%s%s", fs, (fs[strlen(fs) - 1] == '/') ? "" : "/", e->d_name);
        struct stat st;
        int isdir = (stat(full, &st) == 0) && S_ISDIR(st.st_mode);
        char link[512];
        snprintf(link, sizeof(link), "%s%s%s", path, (path[strlen(path) - 1] == '/') ? "" : "/", e->d_name);
        n += snprintf(html + n, 65536 - n, "<p><a href='%s%s'>%s%s</a></p>",
            link, isdir ? "/" : "", e->d_name, isdir ? "/" : "");
    }
    closedir(d);
    n += snprintf(html + n, 65536 - n, "</body></html>");
    sendText(c, "200 OK", "text/html", html);
    free(html);
}

static void sendFile(int c, const char* path) {
    char fs[512];
    snprintf(fs, sizeof(fs), "sdmc:%s", path);
    FILE* f = fopen(fs, "rb");
    if (!f) { sendText(c, "404 Not Found", "text/html", "<h1>Not found</h1>"); return; }
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    char head[256];
    snprintf(head, sizeof(head),
        "HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: %ld\r\nConnection: close\r\n\r\n", size);
    sendAll(c, head, strlen(head));
    char* buf = (char*)malloc(16384);
    int r;
    while ((r = fread(buf, 1, 16384, f)) > 0) sendAll(c, buf, r);
    free(buf);
    fclose(f);
}

int main(int argc, char* argv[]) {
    gfxInitDefault();
    consoleInit(GFX_TOP, NULL);

    u32* socBuf = (u32*)memalign(SOC_ALIGN, SOC_BUFFERSIZE);
    int rc = socInit(socBuf, SOC_BUFFERSIZE);
    printf("socInit: %d\n", rc);

    int srv = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    bind(srv, (struct sockaddr*)&addr, sizeof(addr));
    listen(srv, 5);
    fcntl(srv, F_SETFL, fcntl(srv, F_GETFL, 0) | O_NONBLOCK);

    struct in_addr me;
    me.s_addr = gethostid();
    char url[64];
    snprintf(url, sizeof(url), "http://%s:8080", inet_ntoa(me));
    printf("\nSD card browser:\n%s\n\n", url);
    printf("Or scan the QR code on the\nbottom screen.\n\n");
    printf("Press START to exit.\n");

    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;

        int c = accept(srv, NULL, NULL);
        if (c >= 0) {
            fcntl(c, F_SETFL, fcntl(c, F_GETFL, 0) & ~O_NONBLOCK);
            char req[1024];
            int r = recv(c, req, sizeof(req) - 1, 0);
            if (r > 0) {
                req[r] = 0;
                char path[512] = "/";
                if (sscanf(req, "GET %511s", path) == 1) {
                    urldecode(path);
                    if (strstr(path, "..")) {
                        sendText(c, "403 Forbidden", "text/html", "<h1>No</h1>");
                    } else if (path[strlen(path) - 1] == '/') {
                        sendListing(c, path);
                    } else {
                        sendFile(c, path);
                    }
                }
            }
            close(c);
        }

        drawQR(url);
        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }

    close(srv);
    socExit();
    gfxExit();
    return 0;
}
