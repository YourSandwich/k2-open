/* The materials that were entered by hand, as JSON in a file. The file's name is ours: stock's has no log line. GPLv3. */
#ifndef MODIFYFILE_HPP
#define MODIFYFILE_HPP

#include <string>

#include "filament.hpp"

struct json_object;

void saveModifyFile(const std::string &boxID, const std::string &materialID, filament &material);
json_object *readModifyFile(void);

#endif
