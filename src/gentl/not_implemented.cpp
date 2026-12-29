// The functions of GenTL that this producer does not have. They exist, so that
// an application gets an error code and does not crash.
#include <GenTL.h>

#include "gentl/call.h"

using namespace GenTL;
using fault_lab::not_implemented;

GC_ERROR GC_CALLTYPE GenTL::GCGetPortURL(PORT_HANDLE, char*, size_t*) {
  return not_implemented("GCGetPortURL");
}

GC_ERROR GC_CALLTYPE GenTL::GCReadPortStacked(PORT_HANDLE,
                                              PORT_REGISTER_STACK_ENTRY*,
                                              size_t*) {
  return not_implemented("GCReadPortStacked");
}

GC_ERROR GC_CALLTYPE GenTL::GCWritePortStacked(PORT_HANDLE,
                                               PORT_REGISTER_STACK_ENTRY*,
                                               size_t*) {
  return not_implemented("GCWritePortStacked");
}

GC_ERROR GC_CALLTYPE GenTL::EventGetDataInfo(EVENT_HANDLE, const void*, size_t,
                                             EVENT_DATA_INFO_CMD,
                                             INFO_DATATYPE*, void*, size_t*) {
  return not_implemented("EventGetDataInfo");
}

GC_ERROR GC_CALLTYPE GenTL::IFGetParentTL(IF_HANDLE, TL_HANDLE*) {
  return not_implemented("IFGetParentTL");
}

GC_ERROR GC_CALLTYPE GenTL::DevGetParentIF(DEV_HANDLE, IF_HANDLE*) {
  return not_implemented("DevGetParentIF");
}

GC_ERROR GC_CALLTYPE GenTL::DSGetParentDev(DS_HANDLE, DEV_HANDLE*) {
  return not_implemented("DSGetParentDev");
}

GC_ERROR GC_CALLTYPE GenTL::DSGetBufferChunkData(DS_HANDLE, BUFFER_HANDLE,
                                                 SINGLE_CHUNK_DATA*, size_t*) {
  return not_implemented("DSGetBufferChunkData");
}

GC_ERROR GC_CALLTYPE GenTL::DSGetNumBufferParts(DS_HANDLE, BUFFER_HANDLE,
                                                uint32_t*) {
  return not_implemented("DSGetNumBufferParts");
}

GC_ERROR GC_CALLTYPE GenTL::DSGetBufferPartInfo(DS_HANDLE, BUFFER_HANDLE,
                                                uint32_t, BUFFER_PART_INFO_CMD,
                                                INFO_DATATYPE*, void*,
                                                size_t*) {
  return not_implemented("DSGetBufferPartInfo");
}

GC_ERROR GC_CALLTYPE GenTL::DSAnnounceCompositeBuffer(DS_HANDLE, size_t, void**,
                                                      size_t*, void*,
                                                      BUFFER_HANDLE*) {
  return not_implemented("DSAnnounceCompositeBuffer");
}

GC_ERROR GC_CALLTYPE GenTL::DSGetBufferInfoStacked(DS_HANDLE, BUFFER_HANDLE,
                                                   DS_BUFFER_INFO_STACKED*,
                                                   size_t) {
  return not_implemented("DSGetBufferInfoStacked");
}

GC_ERROR GC_CALLTYPE GenTL::DSGetBufferPartInfoStacked(
    DS_HANDLE, BUFFER_HANDLE, DS_BUFFER_PART_INFO_STACKED*, size_t) {
  return not_implemented("DSGetBufferPartInfoStacked");
}

GC_ERROR GC_CALLTYPE GenTL::DSGetNumFlows(DS_HANDLE, uint32_t*) {
  return not_implemented("DSGetNumFlows");
}

GC_ERROR GC_CALLTYPE GenTL::DSGetFlowInfo(DS_HANDLE, uint32_t, FLOW_INFO_CMD,
                                          INFO_DATATYPE*, void*, size_t*) {
  return not_implemented("DSGetFlowInfo");
}

GC_ERROR GC_CALLTYPE GenTL::DSGetNumBufferSegments(DS_HANDLE, BUFFER_HANDLE,
                                                   uint32_t*) {
  return not_implemented("DSGetNumBufferSegments");
}

GC_ERROR GC_CALLTYPE GenTL::DSGetBufferSegmentInfo(DS_HANDLE, BUFFER_HANDLE,
                                                   uint32_t, SEGMENT_INFO_CMD,
                                                   INFO_DATATYPE*, void*,
                                                   size_t*) {
  return not_implemented("DSGetBufferSegmentInfo");
}
