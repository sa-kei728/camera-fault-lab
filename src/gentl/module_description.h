#pragma once

#include <string>

#include "gentl/producer.h"

namespace fault_lab {

struct ModuleNames {
  const char* id;
  const char* type;  // the name that GenTL gives to this kind of module
  const char* port;
  const char* id_feature;
  const char* description_file;
  const char* product_guid;
  const char* version_guid;
};

const ModuleNames& names(Module module);

// The description of a module other than the camera. It has only the ID as a
// feature. Harvester does not open a module without a description.
std::string make_module_description(Module module);

}  // namespace fault_lab
