#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <malloc.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define SOC_ALIGN 0x1000
#define SOC_BUFFERSIZE 0x100000

int main(int argc, char* argv[]) {
    gfxInitDefault();
    consoleInit(GFX_TOP, NULL);

    u32* socBuf = (u32*)memalign(SOC_ALIGN, SOC_BUFFERSIZE);
    if (socInit(socBuf, SOC_BUFFERSIZE) != 0) {
        printf("Network init failed\n");
    }

    int srv = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080);
    addr.sin_addr.s_addr = gethostid();
    bind(srv, (struct sockaddr*)&addr, sizeof(addr));
    listen(srv, 5);
    fcntl(srv, F_SETFL, fcntl(srv, F_GETFL, 0) | O_NONBLOCK);

    printf("Open this on your tablet:\n");
    printf("http://%s:8080\n\n", inet_ntoa(addr.sin_addr));
    printf("Press START to exit.\n");

    const char* page =
        "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n"
        "Connection: close\r\n\r\n"
        "<html><body><h1>Hello from my 3DS!</h1></body></html>";

    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;

        int c = accept(srv, NULL, NULL);
        if (c >= 0) {
            char buf[512];
            recv(c, buf, sizeof(buf), 0);
            send(c, page, strlen(page), 0);
            close(c);
        }

        gfxFlushBuffers();
        gfxSwapBuffers();
        gspWaitForVBlank();
    }

    close(srv);
    socExit();
    gfxExit();
    return 0;
}
