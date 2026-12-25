/* Function/CxyQrCode.cpp of stock 1.1.8.0's app-server: a QR code as a PNG file. GPLv3. */
#ifndef CXYQRCODE_H
#define CXYQRCODE_H

#include <qrencode.h>

class CxyQrCode
{
public:
    CxyQrCode();
    ~CxyQrCode();
    int Create(const char *path, const char *text, int length);

private:
    QRcode *Encode(const char *text, int length);
    int WritePng(const QRcode *qrcode, const char *path, int multiple);

    int foreground[4]; /* red, green, blue, alpha */
    int background[4];
};

#endif
