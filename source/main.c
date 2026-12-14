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

#define SOC_ALIGN 0x1000
#define SOC_BUFFERSIZE 0x100000

int main(int argc, char* argv[]) {
    gfxInitDefault();
    consoleInit(GFX_TOP, NULL);

    u32* socBuf = (u32*)memalign(SOC_ALIGN, SOC_BUFFERSIZE);
    int rc = socInit(socBuf, SOC_BUFFERSIZE);
    printf("socInit: %d\n", rc);

    int srv = socket(AF_INET, SOCK_STREAM, 0);
    printf("socket: %d\n", srv);

    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port = htons(8080);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);

    int b = bind(srv, (struct sockaddr*)&addr, sizeof(addr));
    printf("bind: %d\n", b);
    int l = listen(srv, 5);
    printf("listen: %d\n", l);
    fcntl(srv, F_SETFL, fcntl(srv, F_GETFL, 0) | O_NONBLOCK);

    struct in_addr me;
    me.s_addr = gethostid();
    printf("\nOpen on your tablet:\nhttp://%s:8080\n\n", inet_ntoa(me));
    printf("Press START to exit.\n");

    const char* body = "<html><body><h1>Hello from my 3DS!</h1></body></html>";
    char page[512];
    snprintf(page, sizeof(page),
        "HTTP/1.1 200 OK\r\nContent-Type: text/html\r\n"
        "Content-Length: %d\r\nConnection: close\r\n\r\n%s",
        (int)strlen(body), body);

    int hits = 0;
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;

        int c = accept(srv, NULL, NULL);
        if (c >= 0) {
            char buf[1024];
            recv(c, buf, sizeof(buf), 0);
            send(c, page, strlen(page), 0);
            close(c);
            hits++;
            printf("Requests served: %d\n", hits);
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
