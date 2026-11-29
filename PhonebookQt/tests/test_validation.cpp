#include "ContactValidator.h"
#include <cassert>
#include <iostream>

int main() {
    for (auto value : {"+78121234567", "88121234567", "+7(812)1234567",
                       "8(812)1234567", "+7(812)123-45-67", "8(812)123-45-67"}) {
        assert(ContactValidator::validPhone(value));
    }
    for (auto value : {"7912365734", "123", "+7999", "8(812)123-4567", "+8(812)1234567"}) {
        assert(!ContactValidator::validPhone(value));
    }
    assert(ContactValidator::validBirthDate("2000-02-29"));
    assert(!ContactValidator::validBirthDate("2025-02-30"));
    assert(!ContactValidator::validEmail("not-an-email"));
    assert(ContactValidator::validEmail("anna@gmail.com"));
    std::cout << "Validation tests passed.\n";
}
