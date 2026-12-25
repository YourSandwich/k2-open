/* Finds "; multicolor_method = N" in a gcode file. The names GCodeParser and ReadAndProcessFile are stock's, those of the
 * other functions are made up. GPLv3. */
#ifndef GCODE_PARSER_HPP
#define GCODE_PARSER_HPP

#include <cstddef>
#include <regex>
#include <functional>
#include <string>

/* So much of a file is read at once, and so much of its end. */
static const size_t READ_SIZE = 0x80000;

struct GcodeParams {
    int multicolorMethod;
};

class GCodeParser
{
  public:
    using Take = std::function<void(const std::string &, void *)>;

    GCodeParser();                                /* 0x151f0c */
    ~GCodeParser();                               /* 0x151f30 */
    int parse(const std::string &path, int mode); /* 0x152714: 0 searches line by line, else by regular expression */
    int method() const;                           /* 0x15294c */
    int getMulticolorMethod() const;              /* 0x152974 */

  private:
    bool match(const std::string &text, int *method);          /* 0x151f54 */
    void searchLines(const std::string &text, void *params);   /* 0x1520b0 */
    void searchPattern(const std::string &text, void *params); /* 0x152200 */
    int ReadAndProcessFile(const std::string &path, size_t front, size_t back, Take take, void *params); /* 0x15226c */

    GcodeParams params;
};

#endif
