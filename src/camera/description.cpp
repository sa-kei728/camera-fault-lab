#include "camera/description.h"

#include <cstdint>
#include <sstream>

#include "camera/camera.h"
#include "camera/registers.h"

namespace fault_lab {
namespace {

const char* const kHead = R"(<?xml version="1.0" encoding="utf-8"?>
<RegisterDescription
    xmlns="http://www.genicam.org/GenApi/Version_1_1"
    xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance"
    xsi:schemaLocation="http://www.genicam.org/GenApi/Version_1_1 http://www.genicam.org/GenApi/GenApiSchema_Version_1_1.xsd"
    ModelName=")";

const char* const kAfterNames = R"("
    ToolTip="A virtual camera for testing how applications handle errors"
    StandardNameSpace="None"
    SchemaMajorVersion="1" SchemaMinorVersion="1" SchemaSubMinorVersion="0"
    MajorVersion="0" MinorVersion="1" SubMinorVersion="0"
    ProductGuid="37ED3440-B217-42C6-AE94-4AB83FA94D07"
    VersionGuid="459BA50D-9116-4BDF-894C-B82133702980">
  <Category Name="Root" NameSpace="Standard">
    <pFeature>ImageFormatControl</pFeature>
    <pFeature>AcquisitionControl</pFeature>
    <pFeature>TransportLayerControl</pFeature>
  </Category>
  <Category Name="ImageFormatControl" NameSpace="Standard">
    <pFeature>Width</pFeature>
    <pFeature>Height</pFeature>
    <pFeature>PixelFormat</pFeature>
  </Category>
  <Category Name="AcquisitionControl" NameSpace="Standard">
    <pFeature>AcquisitionMode</pFeature>
    <pFeature>AcquisitionStart</pFeature>
    <pFeature>AcquisitionStop</pFeature>
  </Category>
  <Category Name="TransportLayerControl" NameSpace="Standard">
    <pFeature>PayloadSize</pFeature>
    <pFeature>TLParamsLocked</pFeature>
  </Category>
)";

// The feature is <name>, and its register is <name>Reg.
void add_register(std::ostream& xml, const char* name, Register address,
                  const char* access) {
  xml << "  <IntReg Name=\"" << name << "Reg\">\n"
      << "    <Address>0x" << std::hex << static_cast<std::uint64_t>(address)
      << std::dec << "</Address>\n"
      << "    <Length>" << kRegisterBytes << "</Length>\n"
      << "    <AccessMode>" << access << "</AccessMode>\n"
      << "    <pPort>" << kPortName << "</pPort>\n"
      << "    <Cachable>NoCache</Cachable>\n"
      << "    <Sign>Unsigned</Sign>\n"
      << "    <Endianess>LittleEndian</Endianess>\n"
      << "  </IntReg>\n";
}

void add_integer(std::ostream& xml, const char* name, Register address,
                 const char* access) {
  xml << "  <Integer Name=\"" << name << "\" NameSpace=\"Standard\">\n"
      << "    <pValue>" << name << "Reg</pValue>\n"
      << "  </Integer>\n";
  add_register(xml, name, address, access);
}

// An enumeration with one entry, because the camera has only one choice yet.
void add_enumeration(std::ostream& xml, const char* name, Register address,
                     const char* entry, std::uint32_t value) {
  xml << "  <Enumeration Name=\"" << name << "\" NameSpace=\"Standard\">\n"
      << "    <EnumEntry Name=\"" << entry << "\" NameSpace=\"Standard\">\n"
      << "      <Value>" << value << "</Value>\n"
      << "    </EnumEntry>\n"
      << "    <pValue>" << name << "Reg</pValue>\n"
      << "  </Enumeration>\n";
  add_register(xml, name, address, "RO");
}

void add_command(std::ostream& xml, const char* name, Register address) {
  xml << "  <Command Name=\"" << name << "\" NameSpace=\"Standard\">\n"
      << "    <pValue>" << name << "Reg</pValue>\n"
      << "    <CommandValue>1</CommandValue>\n"
      << "  </Command>\n";
  add_register(xml, name, address, "RW");
}

}  // namespace

std::string make_description() {
  std::ostringstream xml;
  xml << kHead << kModel << "\" VendorName=\"" << kVendor << kAfterNames;
  add_integer(xml, "Width", Register::kWidth, "RO");
  add_integer(xml, "Height", Register::kHeight, "RO");
  add_enumeration(xml, "PixelFormat", Register::kPixelFormat, "Mono8",
                  kPixelFormatMono8);
  add_integer(xml, "PayloadSize", Register::kPayloadSize, "RO");
  add_enumeration(xml, "AcquisitionMode", Register::kAcquisitionMode,
                  "Continuous", kAcquisitionModeContinuous);
  add_command(xml, "AcquisitionStart", Register::kAcquisitionStart);
  add_command(xml, "AcquisitionStop", Register::kAcquisitionStop);
  add_integer(xml, "TLParamsLocked", Register::kParamsLocked, "RW");
  xml << "  <Port Name=\"" << kPortName << "\"/>\n"
      << "</RegisterDescription>\n";
  return xml.str();
}

}  // namespace fault_lab
