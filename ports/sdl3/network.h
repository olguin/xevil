#pragma once
#include "native.h"
#include <memory>
#include <string>
class RemoteHost {
  public:
    RemoteHost(const std::string &endpoint, const std::string &token);
    ~RemoteHost();
    void poll();
    void present();
    int port() const;
    int clients() const;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
int run_remote_client(const std::string &endpoint, const std::string &token, int frameLimit = 0,
                      int remoteSlot = -1);
void network_self_test();
