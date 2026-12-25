/* Which function answers which address of the page. The class is from libhv 1.3.3's examples/httpd/router.h, copyright
 * ithewei, BSD-3-Clause. */
#ifndef ROUTER_H
#define ROUTER_H

#include "HttpService.h"

class Router {
public:
    static void Register(hv::HttpService &router);
};

#endif
