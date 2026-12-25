/* sscanf as stock's C++ files call it: newer C libraries give C++11 the C99 reading of "%a", the one of the build
 * image still has the old one under the plain name. GPLv3. */
#ifndef SSCANF_C99_HPP
#define SSCANF_C99_HPP

extern "C" int SscanfC99(const char *text, const char *format, ...) __asm__("__isoc99_sscanf")
    __attribute__((format(scanf, 2, 3)));

#endif
