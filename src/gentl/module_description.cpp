#include "gentl/module_description.h"

#include <GenTL.h>

#include <sstream>

namespace fault_lab {
namespace {

// Applications may keep a description by its GUID, so each has its own.
constexpr ModuleNames kSystemNames = {
    kSystemId,
    TLSystemModuleName,
    "TLPort",
    "TLID",
    "camera_fault_lab_system.xml",
    "EAB0C52F-91AA-44D5-8857-7F1EE84CC198",
    "9F907901-9BDC-47AC-BB23-1205348C115A",
};
constexpr ModuleNames kInterfaceNames = {
    kInterfaceId,
    TLInterfaceModuleName,
    "InterfacePort",
    "InterfaceID",
    "camera_fault_lab_interface.xml",
    "18B46DEA-1E91-4F7B-A3F8-BAC20CB5AB7B",
    "5CA309BC-29B7-4A2E-B144-C8424F69F908",
};
constexpr ModuleNames kDeviceNames = {
    kDeviceId,
    TLDeviceModuleName,
    "DevicePort",
    "DeviceID",
    "camera_fault_lab_device.xml",
    "133C6CDD-9AFF-4DC5-A259-05D353BF0256",
    "1375B52A-CDEF-4F65-B0BF-1B0497B5BC2F",
};
constexpr ModuleNames kStreamNames = {
    kStreamId,
    TLDataStreamModuleName,
    "StreamPort",
    "StreamID",
    "camera_fault_lab_stream.xml",
    "B84F54A2-408F-4D55-AEEC-536C5CD703A3",
    "A57FF4EF-1D7B-4216-AEF9-49D16234CECB",
};
// The description of the camera itself comes from the camera.
constexpr ModuleNames kRemoteDeviceNames = {
    kDeviceId, TLRemoteDeviceModuleName, kPortName,
    "",        kDescriptionFileName,     "",
    "",
};

}  // namespace

const ModuleNames& names(Module module) {
  switch (module) {
    case Module::kSystem:
      return kSystemNames;
    case Module::kInterface:
      return kInterfaceNames;
    case Module::kDevice:
      return kDeviceNames;
    case Module::kStream:
      return kStreamNames;
    case Module::kRemoteDevice:
      break;
  }
  return kRemoteDeviceNames;
}

std::string make_module_description(Module module) {
  const ModuleNames& own = names(module);
  std::ostringstream xml;
  xml << R"(<?xml version="1.0" encoding="utf-8"?>
<RegisterDescription
    xmlns="http://www.genicam.org/GenApi/Version_1_1"
    xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance"
    xsi:schemaLocation="http://www.genicam.org/GenApi/Version_1_1 http://www.genicam.org/GenApi/GenApiSchema_Version_1_1.xsd"
    ModelName=")"
      << own.type << "\" VendorName=\"" << kVendor
      << R"(" StandardNameSpace="None"
    SchemaMajorVersion="1" SchemaMinorVersion="1" SchemaSubMinorVersion="0"
    MajorVersion="0" MinorVersion="1" SubMinorVersion="0"
    ProductGuid=")"
      << own.product_guid << "\" VersionGuid=\"" << own.version_guid << "\">\n"
      << "  <Category Name=\"Root\" NameSpace=\"Standard\">\n"
      << "    <pFeature>" << own.id_feature << "</pFeature>\n"
      << "  </Category>\n"
      << "  <String Name=\"" << own.id_feature << "\" NameSpace=\"Standard\">\n"
      << "    <ImposedAccessMode>RO</ImposedAccessMode>\n"
      << "    <Value>" << own.id << "</Value>\n"
      << "  </String>\n"
      << "  <Port Name=\"" << own.port << "\"/>\n"
      << "</RegisterDescription>\n";
  return xml.str();
}

}  // namespace fault_lab
