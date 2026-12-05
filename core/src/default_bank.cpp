#include "files/files.h"
#include "src/core.h"
#include "src/default_bank_data.h"

namespace vjp8 {

const Bank& defaultBank() {
  static const Bank bank = [] {
    Bank b = initBank();
    readBankFile(defaultBankText(), b);
    return b;
  }();
  return bank;
}

}  // namespace vjp8
