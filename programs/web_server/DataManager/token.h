/* The page's token: signed with a key that stock carries, for one printer. web-server 1.1.8.0's 0x73fbc-0x747d8; names
 * are ours. GPLv3. */
#ifndef TOKEN_H
#define TOKEN_H

#include <string>

std::string createToken(const std::string &issuer, const std::string &id, int seconds);
bool verifyToken(const std::string &token, const std::string &issuer, const std::string &id);

#endif
