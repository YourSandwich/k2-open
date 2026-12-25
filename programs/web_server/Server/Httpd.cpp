/* web-server 1.1.8.0's Server/Httpd.cpp (0xcb1d0-0xcd16c). ParseConfile, which nothing calls, is parse_confile of libhv
 * 1.3.3's examples/httpd/httpd.cpp, copyright ithewei, under the BSD-3-Clause licence. The rest: GPLv3. */
/* The example's order: get_ncpu stands before the C++ headers' code. */
#include "hsysinfo.h"
#include "hversion.h"
#include "hssl.h"
#include "hmain.h"
#include "iniparser.h"
#include "hasync.h"

#include <iostream>

#include "FileManager.h"
#include "Httpd.h"
#include "Router.h"
#include "logc.h"

/* The example's options, which nothing reads. */
static const char options[] = "hvc:ts:dp:";
static const option_t long_options[] = {
    {'h', "help", NO_ARGUMENT, NULL},
    {'v', "version", NO_ARGUMENT, NULL},
    {'c', "confile", REQUIRED_ARGUMENT, NULL},
    {'t', "test", NO_ARGUMENT, NULL},
    {'s', "signal", REQUIRED_ARGUMENT, NULL},
    {'d', "daemon", NO_ARGUMENT, NULL},
    {'p', "port", REQUIRED_ARGUMENT, NULL},
};
static const char detail_options[] = R"(
  -h|--help                 Print this information
  -v|--version              Print version
  -c|--confile <confile>    Set configure file, default etc/{program}.conf
  -t|--test                 Test configure file and exit
  -s|--signal <signal>      Send <signal> to process,
                            <signal>=[start,stop,restart,status,reload]
  -d|--daemon               Daemonize
  -p|--port <port>          Set listen port
)";

Httpd::Httpd()
{
}

Httpd::~Httpd()
{
}

int Httpd::ParseConfile(const char *confile)
{
    IniParser ini;
    int ret = ini.LoadFromFile(confile);
    if (ret != 0) {
        logcImpl(3, "Server/Httpd.cpp:46", "Load confile [%s] failed: %d\n", confile, ret);
        exit(-40);
    }
    std::string str = ini.GetValue("logfile");
    if (!str.empty()) {
        strncpy(g_main_ctx.logfile, str.c_str(), sizeof(g_main_ctx.logfile));
    }
    hlog_set_file(g_main_ctx.logfile);
    str = ini.GetValue("loglevel");
    if (!str.empty()) {
        hlog_set_level_by_str(str.c_str());
    }
    str = ini.GetValue("log_filesize");
    if (!str.empty()) {
        hlog_set_max_filesize_by_str(str.c_str());
    }
    str = ini.GetValue("log_remain_days");
    if (!str.empty()) {
        hlog_set_remain_days(atoi(str.c_str()));
    }
    str = ini.GetValue("log_fsync");
    if (!str.empty()) {
        logger_enable_fsync(hlog, hv_getboolean(str.c_str()));
    }
#line 76 /* hlog prints the line */
    hlogi("%s version: %s", g_main_ctx.program_name, hv_compile_version());
    hlog_fsync();

    int processes = 0;
    worker_processes = LIMIT(0, processes, MAXNUM_WORKER_PROCESSES);
    int threads = 0;
    str = ini.GetValue("worker_threads");
    if (str.size() != 0) {
        if (strcmp(str.c_str(), "auto") == 0) {
            threads = get_ncpu();
#line 103
            hlogd("worker_threads=ncpu=%d", threads);
        } else {
            threads = atoi(str.c_str());
        }
    }
    worker_threads = LIMIT(0, threads, 64);
    str = ini.GetValue("worker_connections");
    if (str.size() != 0) {
        worker_connections = atoi(str.c_str());
    }

    int listenPort = 0;
    const char *portArg = get_arg("p");
    if (portArg) {
        listenPort = atoi(portArg);
    }
    if (listenPort == 0) {
        listenPort = ini.Get<int>("port");
    }
    if (listenPort == 0) {
        listenPort = ini.Get<int>("http_port");
    }
    port = listenPort;
    if (HV_WITH_SSL) {
        https_port = ini.Get<int>("https_port");
    }
    if (port == 0 && https_port == 0) {
        logcImpl(3, "Server/Httpd.cpp:135", "Please config listen port!\n");
        exit(-10);
    }

    str = ini.GetValue("base_url");
    if (str.size() != 0) {
        m_service.base_url = str;
    }
    char root[256] = {0};
    snprintf(root, sizeof(root), "%s/%s", FileManagerGetMntUDISKPath(), "creality/userdata");
    logcImpl(1, "Server/Httpd.cpp:151", "%s", root);
    m_service.document_root = root;
    str = ini.GetValue("home_page");
    if (str.size() != 0) {
        m_service.home_page = str;
    }
    str = ini.GetValue("error_page");
    if (str.size() != 0) {
        m_service.error_page = str;
    }
    char index[256] = {0};
    snprintf(index, sizeof(index), "/%s", "creality/userdata/delay_image");
    m_service.index_of = index;
    str = ini.GetValue("limit_rate");
    if (str.size() != 0) {
        m_service.limit_rate = atoi(str.c_str());
    }

    if (https_port > 0) {
        std::string crtFile = ini.GetValue("ssl_certificate");
        std::string keyFile = ini.GetValue("ssl_privatekey");
        std::string caFile = ini.GetValue("ssl_ca_certificate");
#line 181
        hlogi("SSL backend is %s", hssl_backend());
        hssl_ctx_init_param_t param;
        memset(&param, 0, sizeof(param));
        param.crt_file = crtFile.c_str();
        param.key_file = keyFile.c_str();
        param.ca_file = caFile.c_str();
        param.endpoint = HSSL_SERVER;
        if (hssl_ctx_init(&param) == 0) {
#line 189
            hloge("SSL certificate verify failed!");
            exit(0);
        } else {
#line 193
            hlogi("SSL certificate verify ok!");
        }
    }
#line 197
    hlogi("parse_confile('%s') OK", confile);
    return 0;
}

int Httpd::setDefaults()
{
    int processes = 0;
    worker_processes = LIMIT(0, processes, MAXNUM_WORKER_PROCESSES);
    int threads = 0;
    worker_threads = LIMIT(0, threads, 64);
    worker_connections = 1024;
    logcImpl(1, "Server/Httpd.cpp:211", "HV_WITH_SSL :%d\n", HV_WITH_SSL);
    port = 80;
    if (HV_WITH_SSL) {
        https_port = 443;
        hssl_ctx_opt_t option;
        memset(&option, 0, sizeof(option));
        option.crt_file = FileManagerGetCertServerCrtPath();
        option.key_file = FileManagerGetCertServerKeyPath();
        option.endpoint = HSSL_SERVER;
        if (newSslCtx(&option) != 0) {
            logcImpl(1, "Server/Httpd.cpp:222", "newSslCtx failed!\n");
        }
    }
    char root[256] = {0};
    snprintf(root, sizeof(root), "%s", "/usr/share/frontend");
    logcImpl(1, "Server/Httpd.cpp:234", "%s", root);
    m_service.document_root = root;
    m_service.home_page = "index.html";
    char index[256] = {0};
    snprintf(index, sizeof(index), "%s", "/downloads/");
    m_service.index_of = index;
    return 0;
}

void Httpd::start()
{
    setDefaults();
    Router::Register(m_service);
    m_webSocket = WebSocket::GetInstance();
    ws = m_webSocket->getService();
    registerHttpService(&m_service);
    run();
}
