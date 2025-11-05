#pragma once

#include <string>
#include <unistd.h>

class CgroupManager {
public:
    CgroupManager(const std::string& container_id);
    ~CgroupManager();

    // Setup cgroup with limits
    bool setup(size_t memory_limit_mb, int cpu_shares, int pid_limit);

    // Add process to cgroup
    bool addProcess(pid_t pid);

    // Cleanup cgroup
    void cleanup();

private:
    std::string container_id_;
    std::string cgroup_path_;
    bool is_v2_;

    // Helper methods
    bool detectCgroupVersion();
    bool createCgroupV2();
    bool setMemoryLimitV2(size_t limit_mb);
    bool setCpuLimitV2(int shares);
    bool setPidLimitV2(int limit);
    bool writeFile(const std::string& path, const std::string& content);
    std::string readFile(const std::string& path);
};