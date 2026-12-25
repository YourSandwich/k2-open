// Small helpers of the cloud library: checksums, versions, signatures.
#pragma once
#include <openssl/sha.h>
#include <regex.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

#include <string>
#include <vector>

class util {
public:
    // Nothing in the library calls it; the order of the templates in three files shows that a function here used a list of strings.
    static std::vector<std::string> split(const std::string &text, char mark)
    {
        std::vector<std::string> parts;
        size_t from = 0, to;
        while ((to = text.find(mark, from)) != std::string::npos) {
            parts.push_back(text.substr(from, to - from));
            from = to + 1;
        }
        parts.push_back(text.substr(from));
        return parts;
    }
    static int getFileMD5(char *path, char *md5)
    {
        char command[300];
        memset(command, 0, sizeof(command));
        snprintf(command, sizeof(command), "md5sum '%s'", path);
        char line[1024];
        memset(line, 0, sizeof(line));
        FILE *pipe = popen(command, "r");
        if (!pipe)
            return 0;
        fread(line, 1, sizeof(line), pipe);
        pclose(pipe);
        char *end = strrchr(line, '\n');
        if (end)
            *end = 0;
        end = strchr(line, ' ');
        if (end)
            *end = 0;
        strcat(md5, line);
        return 1;
    }
    static int UserGetRegexStr(const char *text, const char *pattern, regmatch_t *found, size_t most)
    {
        regex_t regex;
        int ret = regcomp(&regex, pattern, REG_EXTENDED | REG_NEWLINE);
        if (ret != 0) {
            size_t length = regerror(ret, &regex, NULL, 0);
            char message[length + 1];
            memset(message, 0, length + 1);
            regerror(ret, &regex, message, length);
            regfree(&regex);
            return -1;
        }
        size_t offset = 0, count = 0;
        regmatch_t match[100];
        while (regexec(&regex, text, 100, match, 0) == 0) {
            for (int i = 0; i < 100 && match[i].rm_so != -1; i++) {
                found[count].rm_so = match[i].rm_so + offset;
                found[count].rm_eo = match[i].rm_eo + offset;
                count++;
                if (count >= most)
                    goto end;
            }
            if (match[0].rm_so != -1) {
                offset += match[0].rm_eo;
                text += match[0].rm_eo;
            }
        }
    end:
        regfree(&regex);
        return count;
    }
    // Up to eight numbers of a version, one byte each, the first one on top.
    static uint64_t VersionStringToInt64(char *version)
    {
        int64_t parts[8] = {0};
        regmatch_t match[8] = {{0, 0}};
        int count = UserGetRegexStr(version, "[0-9]{1,3}", match, 8);
        for (int i = 0; i < count; i++) {
            int length = match[i].rm_eo - match[i].rm_so;
            char number[length + 1];
            memset(number, 0, length + 1);
            memcpy(number, version + match[i].rm_so, length);
            parts[i] = atoi(number);
        }
        uint64_t value = 0;
        for (int i = 0; i < count; i++)
            value += parts[i] << (56 - 8 * i);
        return value;
    }
    static bool IsNewerVersion(char *version, char *old) { return VersionStringToInt64(version) > VersionStringToInt64(old); }
    static int get_timezone()
    {
        time_t now = time(NULL);
        struct tm utc = *gmtime(&now);
        time_t asLocal = mktime(&utc);
        struct tm *local = localtime(&asLocal);
        int dst = local->tm_isdst ? 3600 : 0;
        return now - asLocal + dst;
    }
    static std::string get_randstring()
    {
        struct timeval now;
        gettimeofday(&now, NULL);
        struct tm *local = localtime(&now.tv_sec);
        char text[128];
        memset(text, 0, sizeof(text));
        sprintf(text, "%d%02d%02d%02d%02d%02d%ld", local->tm_year + 1900, local->tm_mon + 1, local->tm_mday, local->tm_hour, local->tm_min,
                local->tm_sec, now.tv_usec / 1000);
        return "cl60" + std::string(text) + std::to_string(rand() % 89999 + 10000);
    }
    static std::string get_tbsignstring(std::string &mac, std::string &random, std::string &secret)
    {
        unsigned char digest[SHA256_DIGEST_LENGTH + 1] = {0};
        std::string text = mac + random + secret;
        SHA256((const unsigned char *)text.c_str(), text.length(), digest);
        char hex[65];
        memset(hex, 0, sizeof(hex));
        for (int i = 0; i < SHA256_DIGEST_LENGTH; i++) {
            char byte[3] = {0};
            sprintf(byte, "%02x", digest[i]);
            strcat(hex, byte);
        }
        return hex;
    }
};
