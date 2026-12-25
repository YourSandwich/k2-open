/* The replay's colorMatch.hpp: getInstance 0x1987f8 and request 0x18e60c (a recorder there) forward to stock's. */
#ifndef COLORMATCH_HPP
#define COLORMATCH_HPP
class colorMatch {
public:
    static colorMatch *getInstance();
    void request(const char *path, int *count);
};
#endif
