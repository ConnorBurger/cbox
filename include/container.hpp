#pragma once

#include <string>
#include <vector>

class Container {
public:
    Container(const std::string& command,
              const std::vector<std::string>& args,
              size_t memory_limit_mb = 512,
              int cpu_shares = 1024,
              int pid_limit = 100,
              const std::string& rootfs_path = "");  // NEW: optional rootfs

    int run();

private:
    std::string command_;
    std::vector<std::string> args_;
    std::string rootfs_path_;

    size_t memory_limit_mb_;
    int cpu_shares_;
    int pid_limit_;

    static int childFunc(void* arg);

    void setupMountNamespace();
    void setupHostname();
    void setupRootFilesystem();
    void mountProc();
};