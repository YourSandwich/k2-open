/* The replay's binMaterial.hpp: the material model's binMaterial, and binMaterialMap's getInstance 0x1989f4 and set
 * 0x188aa0 forwarding to stock's (set is a recorder there), so both sides' calls are recorded. */
#ifndef BINMATERIAL_HPP
#define BINMATERIAL_HPP
#include <stdint.h>
#include <time.h>
#include <string>
struct binMaterial {
    binMaterial(int n, std::string m)
    {
        num = n;
        materials = m;
        time = ::time(NULL);
    }
    int num;
    std::string materials;
    uint64_t time;
};
class binMaterialMap {
public:
    static binMaterialMap *getInstance();
    void set(const std::string &box, const binMaterial &material);
};
#endif
