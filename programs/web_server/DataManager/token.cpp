/* web-server 1.1.8.0's token of the page (0x73fbc-0x747d8), made with jwt-cpp 0.7.0-rc.0. The key stays in the user's image
 * (stock_data.tsv). Names are ours, stock names no file here. GPLv3. */
#include "token.h"

#include <iostream>
#include <chrono>

#include "jwt-cpp/jwt.h"
#include "stock_data.h"

static std::string tokenKey = TOKEN_KEY;

std::string createToken(const std::string &issuer, const std::string &id, int seconds)
{
    try {
        auto now = std::chrono::system_clock::now();
        auto end = now + std::chrono::seconds(seconds);
        auto start = now - std::chrono::seconds(10);
        std::string token = jwt::create()
                                .set_issuer(issuer)
                                .set_issued_at(now)
                                .set_not_before(start)
                                .set_expires_at(end)
                                .set_id(id)
                                .sign(jwt::algorithm::hs256{tokenKey});
        return token;
    } catch (const std::exception &e) {
        std::cerr << "生成token失败: " << e.what() << std::endl;
        return "";
    }
}

bool verifyToken(const std::string &token, const std::string &issuer, const std::string &id)
{
    try {
        auto decoded = jwt::decode(token);
        auto verifier = jwt::verify().allow_algorithm(jwt::algorithm::hs256{tokenKey}).with_issuer(issuer).with_id(id);
        verifier.verify(decoded);
        return true;
    } catch (const std::exception &e) {
        std::cerr << "验证token失败: " << e.what() << std::endl;
        return false;
    }
}

int testToken()
{
    std::string issuer = "F008";
    std::string id = TOKEN_TEST_SERIAL;
    int seconds = 3600;
    std::string token = createToken(issuer, id, seconds);
    if (!token.empty()) {
        std::cout << "生成的token: " << token << std::endl;
        bool ok = verifyToken(token, issuer, id);
        std::cout << "token验证结果: " << (ok ? "有效" : "无效") << std::endl;
    }
    return 0;
}
