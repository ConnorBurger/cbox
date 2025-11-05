#define _GNU_SOURCE
#include "container.hpp"
#include "cgroup_manager.hpp"
#include <sched.h>
#include <unistd.h>
#include <sys/wait.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <cstring>
#include <iostream>
#include <cerrno>
#include <sstream>

#define STACK_SIZE (1024 * 1024)

Container::Container(const std::string& command,
                     const std::vector<std::string>& args,
                     size_t memory_limit_mb,
                     int cpu_shares,
                     int pid_limit,
                     const std::string& rootfs_path)
    : command_(command), args_(args),
      memory_limit_mb_(memory_limit_mb),
      cpu_shares_(cpu_shares),
      pid_limit_(pid_limit) {

    if (!rootfs_path.empty()) {
        rootfs_path_ = rootfs_path;
    } else {
        char cwd[1024];
        if (getcwd(cwd, sizeof(cwd)) != nullptr) {
            rootfs_path_ = std::string(cwd) + "/rootfs";
        } else {
            rootfs_path_ = "./rootfs";
        }
    }
}

int Container::run() {
    std::cout << "🚀 Starting container...\n";
    std::cout << "📂 Using rootfs: " << rootfs_path_ << "\n";
    std::cout << "💾 Memory limit: " << memory_limit_mb_ << " MB\n";
    std::cout << "⚡ CPU weight: " << cpu_shares_ << "\n";
    std::cout << "🔢 PID limit: " << pid_limit_ << "\n";

    struct stat st;
    if (stat(rootfs_path_.c_str(), &st) != 0) {
        std::cerr << "❌ Error: rootfs not found at " << rootfs_path_ << "\n";
        std::cerr << "   Run ./create-rootfs.sh first!\n";
        return 1;
    }

    std::ostringstream oss;
    oss << getpid() << "_" << time(nullptr);
    std::string container_id = oss.str();

    CgroupManager cgroup(container_id);
    if (!cgroup.setup(memory_limit_mb_, cpu_shares_, pid_limit_)) {
        std::cerr << "⚠️  Warning: Failed to setup cgroups (continuing anyway)\n";
    }

    char* stack = new char[STACK_SIZE];
    char* stackTop = stack + STACK_SIZE;

    int flags = CLONE_NEWPID | CLONE_NEWNS | CLONE_NEWNET | CLONE_NEWUTS | SIGCHLD;

    pid_t pid = clone(childFunc, stackTop, flags, this);

    if (pid == -1) {
        std::cerr << "❌ clone() failed: " << strerror(errno) << "\n";
        delete[] stack;
        return 1;
    }

    std::cout << "✅ Container process created with PID: " << pid << "\n";

    if (!cgroup.addProcess(pid)) {
        std::cerr << "⚠️  Warning: Failed to add process to cgroup\n";
    }

    int status;
    if (waitpid(pid, &status, 0) == -1) {
        std::cerr << "❌ waitpid() failed: " << strerror(errno) << "\n";
        delete[] stack;
        return 1;
    }

    delete[] stack;

    if (WIFEXITED(status)) {
        std::cout << "📦 Container exited with status: " << WEXITSTATUS(status) << "\n";
        return WEXITSTATUS(status);
    }

    return 1;
}

int Container::childFunc(void* arg) {
    Container* container = static_cast<Container*>(arg);

    std::cout << "🔒 Inside container (PID: " << getpid() << ")\n";

    container->setupMountNamespace();
    container->setupRootFilesystem();
    container->mountProc();
    container->setupHostname();

    std::vector<char*> c_args;
    c_args.push_back(const_cast<char*>(container->command_.c_str()));
    for (const auto& arg : container->args_) {
        c_args.push_back(const_cast<char*>(arg.c_str()));
    }
    c_args.push_back(nullptr);

    std::cout << "▶️  Executing: " << container->command_ << "\n";
    execvp(container->command_.c_str(), c_args.data());

    std::cerr << "❌ execvp() failed: " << strerror(errno) << "\n";
    return 1;
}

void Container::setupMountNamespace() {
    std::cout << "📂 Setting up mount namespace...\n";

    if (mount(nullptr, "/", nullptr, MS_REC | MS_PRIVATE, nullptr) == -1) {
        std::cerr << "⚠️  Warning: Failed to make mounts private: "
                  << strerror(errno) << "\n";
    }
}

void Container::setupRootFilesystem() {
    std::cout << "🌳 Setting up root filesystem with chroot...\n";

    if (chdir(rootfs_path_.c_str()) != 0) {
        std::cerr << "❌ chdir to rootfs failed: " << strerror(errno) << "\n";
        exit(1);
    }

    if (chroot(".") != 0) {
        std::cerr << "❌ chroot failed: " << strerror(errno) << "\n";
        exit(1);
    }

    if (chdir("/") != 0) {
        std::cerr << "❌ chdir to / failed: " << strerror(errno) << "\n";
        exit(1);
    }

    std::cout << "✅ Filesystem isolated!\n";
}

void Container::mountProc() {
    std::cout << "🔧 Mounting /proc...\n";

    if (mount("proc", "/proc", "proc", 0, nullptr) != 0) {
        std::cerr << "⚠️  Warning: Failed to mount /proc: "
                  << strerror(errno) << "\n";
    } else {
        std::cout << "✅ /proc mounted successfully!\n";
    }
}

void Container::setupHostname() {
    std::cout << "🏷️  Setting up hostname...\n";

    const char* hostname = "mycontainer";
    if (sethostname(hostname, strlen(hostname)) == -1) {
        std::cerr << "⚠️  Warning: Failed to set hostname: "
                  << strerror(errno) << "\n";
    }
}