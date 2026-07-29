#include <ev1wl/session.hpp>

int main() {
  ev1wl::SessionOptions options;
  return options.request_timeout.count() > 0 ? 0 : 1;
}
