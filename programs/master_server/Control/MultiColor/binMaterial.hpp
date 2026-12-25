/* Per box the materials in its waste bin, by number. The file's name is ours: stock's has no log line. GPLv3. */
#ifndef BINMATERIAL_HPP
#define BINMATERIAL_HPP

#include <stdint.h>
#include <time.h>
#include <map>
#include <mutex>
#include <string>

struct json_object;

/* Header-inline value constructor: stock's copy (0x1a0c44) sits in multiColor.o, its one caller's object. The default
 * constructor stays '= default': a '{}' one makes one std::map instance of the material model's parity differ. */
struct binMaterial {
    binMaterial() = default;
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
    static binMaterialMap *getInstance()
    {
        if (instance == NULL)
            instance = new binMaterialMap();
        return instance;
    }
    void set(const std::string &box, const binMaterial &material);
    void erase(const std::string &box, int num);
    json_object *apply(const std::string &box, json_object *bins);

private:
    static binMaterialMap *instance;
    std::map<std::string, std::map<int, binMaterial> > boxes;
};

#endif
