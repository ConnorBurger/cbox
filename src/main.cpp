#include "container.hpp"
#include "image_manager.hpp"
#include <iostream>
#include <vector>
#include <string>
#include <iomanip>

struct ContainerConfig {
    std::string command;
    std::vector<std::string> args;
    size_t memory_mb = 512;
    int cpu_weight = 1024;
    int pid_limit = 100;
    std::string image_name;  // NEW: run from image
};

void printUsage(const char* prog) {
    std::cout << "cbox - A lightweight container runtime\n\n";
    std::cout << "USAGE:\n";
    std::cout << "  " << prog << " <command> [options]\n\n";
    std::cout << "COMMANDS:\n";
    std::cout << "  run [OPTIONS] <command|image> [args...]   Run a container\n";
    std::cout << "  build <spec-file>                         Build an image\n";
    std::cout << "  images                                     List all images\n";
    std::cout << "  rmi <image>                               Delete an image\n";
    std::cout << "  help                                      Show this help\n\n";
    std::cout << "RUN OPTIONS:\n";
    std::cout << "  --memory <MB>     Memory limit in MB (default: 512)\n";
    std::cout << "  --cpu <weight>    CPU weight 1-10000 (default: 1024)\n";
    std::cout << "  --pids <limit>    Max number of processes (default: 100)\n\n";
    std::cout << "EXAMPLES:\n";
    std::cout << "  " << prog << " run /bin/bash\n";
    std::cout << "  " << prog << " run --memory 256 /bin/bash\n";
    std::cout << "  " << prog << " run myimage\n";
    std::cout << "  " << prog << " build myimage.spec\n";
    std::cout << "  " << prog << " images\n";
}

bool parseRunArgs(int argc, char* argv[], ContainerConfig& config) {
    int i = 2;
    while (i < argc) {
        std::string arg = argv[i];

        if (arg == "--memory" || arg == "-m") {
            if (i + 1 >= argc) {
                std::cerr << "❌ --memory requires a value\n";
                return false;
            }
            try {
                config.memory_mb = std::stoul(argv[i + 1]);
            } catch (...) {
                std::cerr << "❌ Invalid memory value\n";
                return false;
            }
            i += 2;
        }
        else if (arg == "--cpu" || arg == "-c") {
            if (i + 1 >= argc) {
                std::cerr << "❌ --cpu requires a value\n";
                return false;
            }
            try {
                config.cpu_weight = std::stoi(argv[i + 1]);
            } catch (...) {
                std::cerr << "❌ Invalid CPU value\n";
                return false;
            }
            i += 2;
        }
        else if (arg == "--pids" || arg == "-p") {
            if (i + 1 >= argc) {
                std::cerr << "❌ --pids requires a value\n";
                return false;
            }
            try {
                config.pid_limit = std::stoi(argv[i + 1]);
            } catch (...) {
                std::cerr << "❌ Invalid PID limit\n";
                return false;
            }
            i += 2;
        }
        else if (arg[0] == '-') {
            std::cerr << "❌ Unknown option: " << arg << "\n";
            return false;
        }
        else {
            // Could be image name or command
            config.command = arg;
            i++;
            while (i < argc) {
                config.args.push_back(argv[i]);
                i++;
            }
            break;
        }
    }

    return !config.command.empty();
}

int cmdRun(int argc, char* argv[]) {
    ContainerConfig config;

    if (!parseRunArgs(argc, argv, config)) {
        std::cerr << "❌ Invalid arguments for 'run'\n";
        return 1;
    }

    ImageManager imgMgr;
    std::string rootfs_path;

    // Check if it's an image name
    if (imgMgr.imageExists(config.command)) {
        std::cout << "🖼️  Running from image: " << config.command << "\n";
        config.image_name = config.command;
        rootfs_path = imgMgr.getImageRootfs(config.command);

        // Get default command from image if no args provided
        if (config.args.empty()) {
            config.command = imgMgr.getImageCommand(config.command);
            std::cout << "📝 Using image default command: " << config.command << "\n";
        } else {
            // First arg is the actual command
            config.command = config.args[0];
            config.args.erase(config.args.begin());
        }
    }

    std::cout << "📋 Container Configuration:\n";
    std::cout << "   Command: " << config.command << "\n";
    if (!config.args.empty()) {
        std::cout << "   Args: ";
        for (const auto& arg : config.args) {
            std::cout << arg << " ";
        }
        std::cout << "\n";
    }
    std::cout << "   Memory: " << config.memory_mb << " MB\n";
    std::cout << "   CPU Weight: " << config.cpu_weight << "\n";
    std::cout << "   PID Limit: " << config.pid_limit << "\n";
    std::cout << "\n";

    Container container(config.command, config.args,
                       config.memory_mb, config.cpu_weight, config.pid_limit,
                       rootfs_path);
    return container.run();
}

int cmdBuild(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "❌ Usage: " << argv[0] << " build <spec-file>\n";
        return 1;
    }

    ImageManager imgMgr;
    if (imgMgr.buildImage(argv[2])) {
        std::cout << "\n✅ Build complete!\n";
        std::cout << "Run with: " << argv[0] << " run " << argv[2] << "\n";
        return 0;
    }

    return 1;
}

int cmdImages(int argc, char* argv[]) {
    ImageManager imgMgr;
    auto images = imgMgr.listImages();

    if (images.empty()) {
        std::cout << "No images found. Build one with: " << argv[0] << " build <spec-file>\n";
        return 0;
    }

    std::cout << "\n📦 Available Images:\n\n";
    std::cout << std::left << std::setw(20) << "NAME"
              << std::setw(15) << "SIZE"
              << std::setw(25) << "CREATED"
              << "COMMAND\n";
    std::cout << std::string(80, '-') << "\n";

    for (const auto& img : images) {
        double size_mb = img.size_bytes / (1024.0 * 1024.0);
        std::cout << std::left << std::setw(20) << img.name
                  << std::setw(15) << (std::to_string(static_cast<int>(size_mb)) + " MB")
                  << std::setw(25) << img.created_at
                  << img.default_command << "\n";
    }

    std::cout << "\n";
    return 0;
}

int cmdRmi(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "❌ Usage: " << argv[0] << " rmi <image>\n";
        return 1;
    }

    ImageManager imgMgr;
    std::string image_name = argv[2];

    if (!imgMgr.imageExists(image_name)) {
        std::cerr << "❌ Image not found: " << image_name << "\n";
        return 1;
    }

    std::cout << "🗑️  Deleting image: " << image_name << "\n";
    if (imgMgr.deleteImage(image_name)) {
        std::cout << "✅ Image deleted\n";
        return 0;
    }

    std::cerr << "❌ Failed to delete image\n";
    return 1;
}

int main(int argc, char* argv[]) {
    if (argc < 2) {
        printUsage(argv[0]);
        return 1;
    }

    std::string command = argv[1];

    if (command == "run") {
        return cmdRun(argc, argv);
    }
    else if (command == "build") {
        return cmdBuild(argc, argv);
    }
    else if (command == "images") {
        return cmdImages(argc, argv);
    }
    else if (command == "rmi") {
        return cmdRmi(argc, argv);
    }
    else if (command == "help" || command == "--help" || command == "-h") {
        printUsage(argv[0]);
        return 0;
    }
    else {
        std::cerr << "❌ Unknown command: " << command << "\n\n";
        printUsage(argv[0]);
        return 1;
    }
}