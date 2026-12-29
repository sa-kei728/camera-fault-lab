#include "gentl/stay_loaded.h"

#ifdef _WIN32

#include <GenTL.h>
#include <windows.h>

#include "gentl/call.h"

void fault_lab::stay_loaded() {
  HMODULE module = nullptr;
  if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_PIN |
                             GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                         reinterpret_cast<LPCWSTR>(&stay_loaded),
                         &module) == 0) {
    throw Failure(GenTL::GC_ERR_ERROR, "the producer cannot stay in memory");
  }
}

#else

void fault_lab::stay_loaded() {}

#endif
