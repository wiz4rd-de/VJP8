#include "files/files.h"
#include "src/core.h"
#include "src/default_bank_data.h"

namespace vsx8 {

const Bank& defaultBank() {
  static const Bank bank = [] {
    Bank b = initBank();
    readBankFile(defaultBankText(), b);
    return b;
  }();
  return bank;
}

}  // namespace vsx8
