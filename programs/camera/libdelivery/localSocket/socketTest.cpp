/* A server without a purpose, which nobody calls. libdelivery.so 1.1.8.0, 0x1438c-0x14684. GPLv3. */
#include <iostream>

#include "localSocket/localServer.h"

void testnow()
{
    std::shared_ptr<localEpoll> epoll = std::make_shared<localEpoll>();
    std::string path = "/tmp/testsk";
    localServer server(path, epoll, [](std::shared_ptr<localSocket> &, std::shared_ptr<localData> &) {});
    server.start();
    while (1)
        epoll->run(1);
}
