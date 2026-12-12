#pragma once

#include "./../chips.hpp"

#include <cstdint>

namespace l3 {

class CriticalSection {
public:
  CriticalSection() : primask_(__get_PRIMASK()) {
    __disable_irq();
  }

  ~CriticalSection() {
    __set_PRIMASK(primask_);
  }

  CriticalSection(const CriticalSection &) = delete;
  CriticalSection &operator=(const CriticalSection &) = delete;

private:
  std::uint32_t primask_;
};

} // namespace l3
