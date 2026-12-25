// The files with the account and the device's token: JSON, AES-128-CBC with a key that is the same in every printer, Base64.
#pragma once
#include <json-c/json.h>
#include <openssl/aes.h>
#include <stdlib.h>
#include <string.h>

#include <fstream>
#include <string>

#include "stock_data.h"
#include "internal/Base64.h"

class fileCoding {
public:
    static int writeFile(const std::string &path, const std::string &text)
    {
        std::ofstream file(path);
        if (file.fail())
            return -1;
        file << text;
        return 0;
    }
    static std::string readFile(const std::string &path)
    {
        std::string text;
        std::ifstream file(path);
        if (file.fail())
            return text;
        char part[1024];
        while (!file.eof()) {
            file.read(part, sizeof(part));
            text += std::string(part, file.gcount());
        }
        return text;
    }
    static std::string encrypt(const std::string &text)
    {
        std::string result;
        int size = text.length();
        if (size == 0)
            return result;
        size_t length = size % 16 == 0 ? size : 16 - size % 16 + size;
        unsigned char coded[length] = {0};  // stock reads text up to this length too, behind its end
        AES_KEY key;
        AES_set_encrypt_key((const unsigned char *)FILE_KEY, 128, &key);
        unsigned char iv[16];
        memcpy(iv, FILE_IV, sizeof(iv));
        AES_cbc_encrypt((const unsigned char *)text.c_str(), coded, length, &key, iv, AES_ENCRYPT);
        char *out = (char *)malloc(length * 8);
        memset(out, 0, length * 8);
        Base64_encode(out, length * 8, coded, length);
        result = std::string(out, length * 8);
        free(out);
        return result;
    }
    static std::string decrypt(const std::string &text)
    {
        std::string result;
        int length = text.length();
        if (length == 0)
            return result;
        unsigned char *coded = (unsigned char *)malloc(length);
        memset(coded, 0, length);
        int size = Base64_decode(coded, length, text.c_str(), length);
        unsigned char *plain = (unsigned char *)malloc(size);
        memset(plain, 0, size);
        unsigned char iv[16];
        memcpy(iv, FILE_IV, sizeof(iv));
        AES_KEY key;
        AES_set_decrypt_key((const unsigned char *)FILE_KEY, 128, &key);
        AES_cbc_encrypt(coded, plain, size, &key, iv, AES_DECRYPT);
        result = std::string((char *)plain, size);
        free(coded);
        free(plain);
        return result;
    }
    static std::string decryptFromFile(const std::string &path) { return decrypt(readFile(path)); }
    static int encryptToFile(const std::string &path, const std::string &text) { return writeFile(path, encrypt(text)); }
    static json_object *decryptJsonFromFile(const std::string &path)
    {
        std::string text = decryptFromFile(path);
        if (text.empty())
            return NULL;
        return json_tokener_parse(text.c_str());
    }
    static int encryptJsonToFile(const std::string &path, json_object *object)
    {
        if (!object)
            return -1;
        return encryptToFile(path, json_object_to_json_string_ext(object, 0));
    }
};
