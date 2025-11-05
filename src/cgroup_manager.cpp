#include "cgroup_manager.hpp"
#include <fstream>
#include <sstream>
#include <iostream>
#include <unistd.h>
#include <sys/stat.h>
#include <cstring>
#include <cerrno>

CgroupManager::CgroupManager(const std::string& container_id)
    : container_id_(container_id) {
    is_v2_ = detectCgroupVersion();
    cgroup_path_ = "/sys/fs/cgroup/mycontainer_" + container_id_;
}

CgroupManager::~CgroupManager() {
    cleanup();
}

bool CgroupManager::detectCgroupVersion() {
    struct stat st;
    if (stat("/sys/fs/cgroup/cgroup.controllers", &st) == 0) {
        std::cout << "✅ Detected cgroups v2\n";
        return true;
    }
    std::cout << "⚠️  Detected cgroups v1\n";
    return false;
}

bool CgroupManager::setup(size_t memory_limit_mb, int cpu_shares, int pid_limit) {
    std::cout << "🔧 Setting up cgroup: " << cgroup_path_ << "\n";

    if (!createCgroupV2()) {
        return false;
    }

    bool success = true;

    if (memory_limit_mb > 0) {
        success &= setMemoryLimitV2(memory_limit_mb);
    }

    if (cpu_shares > 0) {
        success &= setCpuLimitV2(cpu_shares);
    }

    if (pid_limit > 0) {
        success &= setPidLimitV2(pid_limit);
    }

    return success;
}

bool CgroupManager::createCgroupV2() {
    if (mkdir(cgroup_path_.c_str(), 0755) != 0 && errno != EEXIST) {
        std::cerr << "❌ Failed to create cgroup: " << strerror(errno) << "\n";
        return false;
    }

    std::cout << "✅ Cgroup created\n";
    return true;
}

bool CgroupManager::setMemoryLimitV2(size_t limit_mb) {
    size_t limit_bytes = limit_mb * 1024 * 1024;
    std::string memory_max = cgroup_path_ + "/memory.max";

    std::ostringstream oss;
    oss << limit_bytes;

    if (writeFile(memory_max, oss.str())) {
        std::cout << "✅ Memory limit set to " << limit_mb << " MB\n";
        return true;
    }

    std::cerr << "⚠️  Failed to set memory limit\n";
    return false;
}

bool CgroupManager::setCpuLimitV2(int shares) {
    std::string cpu_weight = cgroup_path_ + "/cpu.weight";

    std::ostringstream oss;
    oss << shares;

    if (writeFile(cpu_weight, oss.str())) {
        std::cout << "✅ CPU weight set to " << shares << "\n";
        return true;
    }

    std::cerr << "⚠️  Failed to set CPU limit\n";
    return false;
}

bool CgroupManager::setPidLimitV2(int limit) {
    std::string pids_max = cgroup_path_ + "/pids.max";

    std::ostringstream oss;
    oss << limit;

    if (writeFile(pids_max, oss.str())) {
        std::cout << "✅ PID limit set to " << limit << "\n";
        return true;
    }

    std::cerr << "⚠️  Failed to set PID limit\n";
    return false;
}

bool CgroupManager::addProcess(pid_t pid) {
    std::string cgroup_procs = cgroup_path_ + "/cgroup.procs";

    std::ostringstream oss;
    oss << pid;

    if (writeFile(cgroup_procs, oss.str())) {
        std::cout << "✅ Process " << pid << " added to cgroup\n";
        return true;
    }

    std::cerr << "❌ Failed to add process to cgroup\n";
    return false;
}

void CgroupManager::cleanup() {
    std::cout << "🧹 Cleaning up cgroup...\n";

    if (rmdir(cgroup_path_.c_str()) == 0) {
        std::cout << "✅ Cgroup removed\n";
    } else if (errno != ENOENT) {
        std::cerr << "⚠️  Warning: Failed to remove cgroup: "
                  << strerror(errno) << "\n";
    }
}

bool CgroupManager::writeFile(const std::string& path, const std::string& content) {
    std::ofstream file(path);
    if (!file.is_open()) {
        return false;
    }

    file << content;
    file.close();

    return !file.fail();
}

std::string CgroupManager::readFile(const std::string& path) {
    std::ifstream file(path);
    if (!file.is_open()) {
        return "";
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}