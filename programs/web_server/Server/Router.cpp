/* web-server 1.1.8.0's router (0xd6558-0xda9d4): libhv 1.3.3's examples/httpd/router.cpp, copyright ithewei, under the
 * BSD-3-Clause licence, with Creality's addresses behind it. The sample addresses answer in stock too. */
#include "Router.h"

#include <iostream>

#include "HttpdHandler.h"
#include "hthread.h"
#include "hasync.h"
#include "requests.h"

void Router::Register(hv::HttpService &router)
{
    router.preprocessor = Handler::preprocessor;
    router.postprocessor = Handler::postprocessor;

    router.GET("/ping", [](HttpRequest *, HttpResponse *resp) { return resp->String("pong"); });

    router.GET("/data", [](HttpRequest *, HttpResponse *resp) {
        static char data[] = "0123456789";
        return resp->Data(data, 10);
    });

    router.GET("/html/index.html", [](HttpRequest *, HttpResponse *resp) { return resp->File("html/index.html"); });

    router.GET("/paths", [&router](HttpRequest *, HttpResponse *resp) { return resp->Json(router.Paths()); });

    router.GET("/get", [](HttpRequest *req, HttpResponse *resp) {
        resp->json["origin"] = req->client_addr.ip;
        resp->json["url"] = req->url;
        resp->json["args"] = req->query_params;
        resp->json["headers"] = req->headers;
        return 200;
    });

    router.GET("/service", [](const HttpContextPtr &ctx) {
        ctx->setContentType("application/json");
        ctx->set("base_url", ctx->service->base_url);
        ctx->set("home_page", ctx->service->home_page);
        ctx->set("error_page", ctx->service->error_page);
        ctx->set("index_of", ctx->service->index_of);
        return 200;
    });

    router.POST("/echo", [](const HttpContextPtr &ctx) { return ctx->send(ctx->body(), ctx->type()); });

    router.GET("/wildcard*", [](HttpRequest *req, HttpResponse *resp) {
        std::string str = req->path + " match /wildcard*";
        return resp->String(str);
    });

    router.GET("/async", [](const HttpRequestPtr &, const HttpResponseWriterPtr &writer) {
        writer->Begin();
        writer->WriteHeader("X-Response-tid", hv_gettid());
        writer->WriteHeader("Content-Type", "text/plain");
        writer->WriteBody("This is an async response.\n");
        writer->End();
    });

    router.GET("/www.*", [](const HttpRequestPtr &req, const HttpResponseWriterPtr &writer) {
        HttpRequestPtr req2(new HttpRequest);
        req2->url = req->path.substr(1);
        requests::async(req2, [writer](const HttpResponsePtr &resp2) {
            writer->Begin();
            if (resp2 == NULL) {
                writer->WriteStatus(HTTP_STATUS_NOT_FOUND);
                writer->WriteHeader("Content-Type", "text/html");
                writer->WriteBody("<center><h1>404 Not Found</h1></center>");
            } else {
                writer->WriteResponse(resp2.get());
            }
            writer->End();
        });
    });

    router.GET("/sleep", Handler::sleep);
    router.GET("/setTimeout", Handler::setTimeout);
    router.GET("/query", Handler::query);
    router.POST("/kv", Handler::kv);
    router.POST("/json", Handler::json);
    router.POST("/form", Handler::form);
    router.POST("/test", Handler::test);
    router.POST("/grpc", Handler::grpc);
    router.Delete("/group/:group_name/user/:user_id", Handler::restful);
    router.POST("/login", Handler::login);
    router.POST("/upload", Handler::upload);
    router.POST("/upload/{filename}", Handler::recvLargeFile);
    router.GET("/downloads/video/{filename}", Handler::sendVideoFile);
    router.GET("/downloads/gcode/{filename}", Handler::sendGcodeFile);
    router.GET("/downloads/thumbnail/{filename}", Handler::sendThumbnailFile);
    router.GET("/downloads/humbnail/*", Handler::sendHumbnailFile);
    router.GET("/sse", Handler::sse);
    router.GET("/info", Handler::getInfo);
    router.POST("/call/webrtc_local", Handler::callWebrtc);
}
