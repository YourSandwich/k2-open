/* wipe_data of stock 1.1.8.0: removes what the user or the maker's test left on the printer and restarts it. GPLv3.
   No name of the source is left in stock; those of the functions were chosen here.
   DANGER: it deletes files as root. Start it only where nothing can be lost (tests/services/start_diff.sh). */
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "/var/run/wipe.sock"

void restart(void)
{
    system("/usr/bin/mcu_reset.sh");
    system("/sbin/reboot -f");
}

void wipe_part(void)
{
    system("/etc/init.d/klipper stop");
    system("/bin/rm -rf /mnt/UDISK/ai_image");
    system("/bin/rm -rf /mnt/UDISK/timelapse");
    system("/bin/rm -rf '/mnt/UDISK/lost+found'");
    system("/bin/rm -rf /overlay/upper/*");
    system("/bin/sync");
    restart();
}

void wipe_all(void)
{
    system("/etc/init.d/rcK");
    system("/etc/init.d/klipper stop");
    system("/etc/init.d/app stop");
    system("/etc/init.d/app3_0 stop");
    system("/etc/init.d/cx_ai_middleware stop");
    system("/etc/init.d/device_manager stop");
    system("/etc/init.d/mdns stop");
    system("ACTION=stop /usr/bin/auto_uvc.sh");
    system("/sbin/swapoff -a");
    system("rm -f /mnt/UDISK/creality/userdata/config/system_config.json");
    system("/usr/bin/find /mnt/UDISK/ -path '/mnt/UDISK/creality' -prune -o -path '/mnt/UDISK/machine_production_info' -prune -o "
           "-path '/mnt/UDISK/' -o -print -exec rm -rf {} \\;");
    system("/bin/rm -rf /overlay/upper/*");
    system("/bin/sync");
    restart();
}

int main(void)
{
    struct sockaddr_un address;
    int server, ret;

    signal(SIGTERM, SIG_IGN);
    server = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server == -1) {
        puts("create socket error");
        return -1;
    }
    memset(address.sun_path, 0, sizeof(address.sun_path));
    address.sun_family = AF_UNIX;
    strcpy(address.sun_path, SOCKET_PATH);
    ret = unlink(SOCKET_PATH);
    if (ret > 0 || ret < -ENOENT) {
        puts("unlink error");
        return -1;
    }
    if (bind(server, (struct sockaddr *)&address, sizeof(address)) == -1) {
        puts("bind error");
        return -1;
    }
    if (listen(server, 2) == -1) {
        puts("listem error");
        return -1;
    }
    while (1) {
        struct sockaddr peer;
        socklen_t length = sizeof(peer);
        char data[256];
        int client = accept(server, &peer, &length);

        if (client != -1) {
            memset(data, 0, sizeof(data));
            ret = recv(client, data, sizeof(data), 0);
            if (ret > 0) {
                printf("recv data from client, data: %s, ret=%d\n", data, ret);
                if (strstr(data, "part")) {
                    ret = send(client, "ok", 2, 0);
                    wipe_part();
                } else if (strstr(data, "all")) {
                    ret = send(client, "ok", 2, 0);
                    wipe_all();
                } else {
                    ret = send(client, data, strlen(data), 0);
                }
                if (ret <= 0)
                    puts("send data error.");
            } else {
                puts("recv data error.");
            }
            close(client);
        }
    }
}
