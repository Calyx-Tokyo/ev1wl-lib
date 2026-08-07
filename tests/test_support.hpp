#pragma once

#include <exception>
#include <iostream>
#include <string>

namespace ev1wl_test {

inline int failures = 0;

inline void check(bool condition, const char* expression, const char* file,
                  int line) {
  if (condition) {
    return;
  }
  ++failures;
  std::cerr << file << ':' << line << ": check failed: " << expression << '\n';
}

template <typename Exception, typename Callable>
void checkThrows(Callable&& callable, const char* expression, const char* file,
                 int line) {
  try {
    callable();
  } catch (const Exception&) {
    return;
  } catch (const std::exception& error) {
    ++failures;
    std::cerr << file << ':' << line << ": wrong exception for " << expression
              << ": " << error.what() << '\n';
    return;
  }
  ++failures;
  std::cerr << file << ':' << line << ": expected exception: " << expression
            << '\n';
}

inline int finish() {
  if (failures == 0) {
    std::cout << "all checks passed\n";
  }
  return failures == 0 ? 0 : 1;
}

}  // namespace ev1wl_test

#define EV1WL_CHECK(expression) \
  ::ev1wl_test::check(static_cast<bool>(expression), #expression, __FILE__, __LINE__)
#define EV1WL_CHECK_THROWS(exception_type, expression)                    \
  ::ev1wl_test::checkThrows<exception_type>([&]() { (void)(expression); }, \
                                             #expression, __FILE__, __LINE__)
