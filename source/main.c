#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <malloc.h>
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
    memset(fb, 255, w * h * 3);

    int scale = 6;
    int size = qr.size * scale;
    int left = (h - size) / 2;
    int top = (w - size) / 2;

    for (int y = 0; y < qr.size; y++) {
        for (int x = 0; x < qr.size; x++) {
            if (!qrcode_getModule(&qr, x, y)) continue;
            for (int dy = 0; dy < scale; dy++) {
                for (int dx = 0; dx < scale; dx++) {
                    int sx = top + y * scale + dy;
                    int sy = left + x * scale + dx;
                    int pos = (sx * h + (h - 1 - sy)) * 3;
                    fb[pos] = 0;
                    fb[pos + 1] = 0;
                    fb[pos + 2] = 0;
                }
            }
        }
    }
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
    printf("\nOpen on your tablet:\n%s\n\n", url);
    printf("Or scan the QR code on the\nbottom screen.\n\n");
    printf("Press START to exit.\n");

    const char* body = "<html><body><h1>Hello from my 3DS!</h1></body></html>";
    char page[512];
    snprintf(page, sizeof(page),
        "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n"
        "Content-Length: %d\r\nConnection: close\r\n\r\n%s",
        (int)strlen(body), body);

    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;

        int c = accept(srv, NULL, NULL);
        if (c >= 0) {
            char buf[1024];
            recv(c, buf, sizeof(buf), 0);
            send(c, page, strlen(page), 0);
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
