#include "camera/description.h"

#include <cstddef>
#include <cstdint>
#include <iomanip>
#include <sstream>

#include "camera/camera.h"
#include "camera/limits.h"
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
    VersionGuid="3F575F66-D206-4143-A9A2-63C25705E91F">
  <Category Name="Root" NameSpace="Standard">
    <pFeature>DeviceControl</pFeature>
    <pFeature>ImageFormatControl</pFeature>
    <pFeature>AcquisitionControl</pFeature>
    <pFeature>TransportLayerControl</pFeature>
  </Category>
  <Category Name="DeviceControl" NameSpace="Standard">
    <pFeature>DeviceVendorName</pFeature>
    <pFeature>DeviceModelName</pFeature>
    <pFeature>DeviceSerialNumber</pFeature>
  </Category>
  <Category Name="ImageFormatControl" NameSpace="Standard">
    <pFeature>Width</pFeature>
    <pFeature>Height</pFeature>
    <pFeature>PixelFormat</pFeature>
    <pFeature>TestPattern</pFeature>
  </Category>
  <Category Name="AcquisitionControl" NameSpace="Standard">
    <pFeature>AcquisitionMode</pFeature>
    <pFeature>AcquisitionStart</pFeature>
    <pFeature>AcquisitionStop</pFeature>
    <pFeature>AcquisitionFrameRate</pFeature>
    <pFeature>ExposureTime</pFeature>
  </Category>
  <Category Name="TransportLayerControl" NameSpace="Standard">
    <pFeature>PayloadSize</pFeature>
    <pFeature>TLParamsLocked</pFeature>
  </Category>
)";

// The feature is <name>, and its register is <name>Reg.
struct Feature {
  const char* name;
  Register address;
  const char* access = "RW";
  const char* visibility = "Beginner";
};

// The schema fixes the order of the elements in each function below.
void add_register(std::ostream& xml, const Feature& feature) {
  const bool is_float = register_bytes(feature.address) == kFloatBytes;
  const char* const type = is_float ? "FloatReg" : "IntReg";
  xml << "  <" << type << " Name=\"" << feature.name << "Reg\">\n"
      << "    <Address>0x" << std::hex
      << static_cast<std::uint64_t>(feature.address) << std::dec
      << "</Address>\n"
      << "    <Length>" << register_bytes(feature.address) << "</Length>\n"
      << "    <AccessMode>" << feature.access << "</AccessMode>\n"
      << "    <pPort>" << kPortName << "</pPort>\n"
      << "    <Cachable>NoCache</Cachable>\n"
      << (is_float ? "" : "    <Sign>Unsigned</Sign>\n")
      << "    <Endianess>LittleEndian</Endianess>\n"
      << "  </" << type << ">\n";
}

void begin_feature(std::ostream& xml, const char* type,
                   const Feature& feature) {
  xml << "  <" << type << " Name=\"" << feature.name
      << "\" NameSpace=\"Standard\">\n"
      << "    <Visibility>" << feature.visibility << "</Visibility>\n";
  if (is_fixed_while_acquiring(feature.address)) {
    xml << "    <pIsLocked>TLParamsLocked</pIsLocked>\n";
  }
}

void add_value(std::ostream& xml, const Feature& feature) {
  xml << "    <pValue>" << feature.name << "Reg</pValue>\n";
}

void add_integer(std::ostream& xml, const Feature& feature,
                 const IntegerRange& range) {
  begin_feature(xml, "Integer", feature);
  add_value(xml, feature);
  xml << "    <Min>" << range.min << "</Min>\n"
      << "    <Max>" << range.max << "</Max>\n"
      << "    <Inc>" << range.step << "</Inc>\n"
      << "  </Integer>\n";
  add_register(xml, feature);
}

void add_size(std::ostream& xml, const Feature& feature) {
  begin_feature(xml, "Integer", feature);
  add_value(xml, feature);
  xml << "    <Unit>B</Unit>\n"
      << "  </Integer>\n";
  add_register(xml, feature);
}

void add_float(std::ostream& xml, const Feature& feature,
               const FloatRange& range, const char* unit) {
  begin_feature(xml, "Float", feature);
  add_value(xml, feature);
  xml << "    <Min>" << range.min << "</Min>\n"
      << "    <Max>" << range.max << "</Max>\n"
      << "    <Unit>" << unit << "</Unit>\n"
      << "  </Float>\n";
  add_register(xml, feature);
}

template <std::size_t Count>
void add_enumeration(std::ostream& xml, const Feature& feature,
                     const Choices<Count>& choices) {
  begin_feature(xml, "Enumeration", feature);
  for (const Choice& entry : choices.entries) {
    xml << "    <EnumEntry Name=\"" << entry.name
        << "\" NameSpace=\"Standard\">\n"
        << "      <Value>" << entry.value << "</Value>\n"
        << "    </EnumEntry>\n";
  }
  add_value(xml, feature);
  xml << "  </Enumeration>\n";
  add_register(xml, feature);
}

void add_command(std::ostream& xml, const Feature& feature) {
  begin_feature(xml, "Command", feature);
  add_value(xml, feature);
  xml << "    <CommandValue>1</CommandValue>\n"
      << "  </Command>\n";
  add_register(xml, feature);
}

// The value never changes, so it stands here and not in a register.
void add_string(std::ostream& xml, const char* name, const char* visibility,
                const char* value) {
  xml << "  <String Name=\"" << name << "\" NameSpace=\"Standard\">\n"
      << "    <Visibility>" << visibility << "</Visibility>\n"
      << "    <ImposedAccessMode>RO</ImposedAccessMode>\n"
      << "    <Value>" << value << "</Value>\n"
      << "  </String>\n";
}

}  // namespace

std::string make_description(const IntegerRange& width,
                             const IntegerRange& height, bool has_video) {
  std::ostringstream xml;
  xml << std::setprecision(10);  // enough to write each limit in full
  xml << kHead << kModel << "\" VendorName=\"" << kVendor << kAfterNames;
  add_string(xml, "DeviceVendorName", "Beginner", kVendor);
  add_string(xml, "DeviceModelName", "Beginner", kModel);
  add_string(xml, "DeviceSerialNumber", "Expert", kSerialNumber);
  add_integer(xml, {"Width", Register::kWidth}, width);
  add_integer(xml, {"Height", Register::kHeight}, height);
  add_enumeration(xml, {"PixelFormat", Register::kPixelFormat}, kPixelFormats);
  if (has_video) {
    add_enumeration(xml, {"TestPattern", Register::kTestPattern},
                    kTestPatternsOfVideo);
  } else {
    add_enumeration(xml, {"TestPattern", Register::kTestPattern},
                    kTestPatterns);
  }
  add_enumeration(xml, {"AcquisitionMode", Register::kAcquisitionMode},
                  kAcquisitionModes);
  add_command(xml, {"AcquisitionStart", Register::kAcquisitionStart});
  add_command(xml, {"AcquisitionStop", Register::kAcquisitionStop});
  add_float(xml, {"AcquisitionFrameRate", Register::kAcquisitionFrameRate},
            kFrameRateRange, "Hz");
  add_float(xml, {"ExposureTime", Register::kExposureTime}, kExposureTimeRange,
            "us");
  add_size(xml, {"PayloadSize", Register::kPayloadSize, "RO", "Expert"});
  add_integer(xml,
              {"TLParamsLocked", Register::kParamsLocked, "RW", "Invisible"},
              kParamsLockedRange);
  xml << "  <Port Name=\"" << kPortName << "\"/>\n"
      << "</RegisterDescription>\n";
  return xml.str();
}

}  // namespace fault_lab
