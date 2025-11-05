#include "image_manager.hpp"
#include <fstream>
#include <sstream>
#include <iostream>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#include <cstring>
#include <cerrno>
#include <ctime>
#include <iomanip>

ImageManager::ImageManager() {
    char cwd[1024];
    if (getcwd(cwd, sizeof(cwd)) != nullptr) {
        images_dir_ = std::string(cwd) + "/images";
    } else {
        images_dir_ = "./images";
    }

    // Create images directory if it doesn't exist
    mkdir(images_dir_.c_str(), 0755);
}

bool ImageManager::buildImage(const std::string& spec_file) {
    std::cout << "🔨 Building image from: " << spec_file << "\n";

    std::ifstream file(spec_file);
    if (!file.is_open()) {
        std::cerr << "❌ Cannot open spec file: " << spec_file << "\n";
        return false;
    }

    std::string image_name;
    std::string source_dir;
    std::string default_cmd = "/bin/bash";

    std::string line;
    while (std::getline(file, line)) {
        // Skip comments and empty lines
        if (line.empty() || line[0] == '#') continue;

        std::istringstream iss(line);
        std::string key, value;
        iss >> key;
        std::getline(iss, value);

        // Trim leading whitespace
        size_t start = value.find_first_not_of(" \t");
        if (start != std::string::npos) {
            value = value.substr(start);
        }

        if (key == "NAME") {
            image_name = value;
        } else if (key == "FROM") {
            source_dir = value;
        } else if (key == "CMD") {
            default_cmd = value;
        }
    }

    file.close();

    if (image_name.empty() || source_dir.empty()) {
        std::cerr << "❌ Invalid spec file. Must contain NAME and FROM\n";
        return false;
    }

    return createImageFromDirectory(source_dir, image_name, default_cmd);
}

bool ImageManager::createImageFromDirectory(const std::string& source_dir,
                                            const std::string& image_name,
                                            const std::string& default_cmd) {
    std::string image_path = images_dir_ + "/" + image_name;
    std::string rootfs_path = image_path + "/rootfs";

    std::cout << "📦 Creating image: " << image_name << "\n";
    std::cout << "📂 Source: " << source_dir << "\n";

    // Check if source exists
    struct stat st;
    if (stat(source_dir.c_str(), &st) != 0) {
        std::cerr << "❌ Source directory not found: " << source_dir << "\n";
        return false;
    }

    // Create image directories
    if (mkdir(image_path.c_str(), 0755) != 0 && errno != EEXIST) {
        std::cerr << "❌ Failed to create image directory\n";
        return false;
    }

    // Copy rootfs
    std::cout << "📋 Copying filesystem...\n";
    std::string cmd = "cp -r " + source_dir + " " + rootfs_path;
    if (system(cmd.c_str()) != 0) {
        std::cerr << "❌ Failed to copy rootfs\n";
        return false;
    }

    // Create and save manifest
    ImageInfo info;
    info.name = image_name;
    info.version = "1.0";
    info.default_command = default_cmd;
    info.size_bytes = getDirectorySize(rootfs_path);

    // Get current timestamp
    std::time_t now = std::time(nullptr);
    char buf[100];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&now));
    info.created_at = buf;

    if (!saveManifest(image_path, info)) {
        std::cerr << "❌ Failed to save manifest\n";
        return false;
    }

    std::cout << "✅ Image created successfully!\n";
    std::cout << "   Name: " << info.name << "\n";
    std::cout << "   Size: " << (info.size_bytes / (1024 * 1024)) << " MB\n";
    std::cout << "   Command: " << info.default_command << "\n";

    return true;
}

std::vector<ImageInfo> ImageManager::listImages() {
    std::vector<ImageInfo> images;

    DIR* dir = opendir(images_dir_.c_str());
    if (!dir) {
        return images;
    }

    struct dirent* entry;
    while ((entry = readdir(dir)) != nullptr) {
        if (entry->d_type == DT_DIR &&
            strcmp(entry->d_name, ".") != 0 &&
            strcmp(entry->d_name, "..") != 0) {

            std::string image_path = images_dir_ + "/" + entry->d_name;
            ImageInfo info = loadManifest(image_path);

            if (!info.name.empty()) {
                images.push_back(info);
            }
        }
    }

    closedir(dir);
    return images;
}

std::string ImageManager::getImageRootfs(const std::string& image_name) {
    return images_dir_ + "/" + image_name + "/rootfs";
}

bool ImageManager::imageExists(const std::string& image_name) {
    std::string image_path = images_dir_ + "/" + image_name;
    struct stat st;
    return stat(image_path.c_str(), &st) == 0;
}

std::string ImageManager::getImageCommand(const std::string& image_name) {
    std::string image_path = images_dir_ + "/" + image_name;
    ImageInfo info = loadManifest(image_path);
    return info.default_command;
}

bool ImageManager::deleteImage(const std::string& image_name) {
    std::string image_path = images_dir_ + "/" + image_name;
    std::string cmd = "rm -rf " + image_path;
    return system(cmd.c_str()) == 0;
}

bool ImageManager::saveManifest(const std::string& image_path, const ImageInfo& info) {
    std::string manifest_file = image_path + "/manifest.json";
    std::ofstream file(manifest_file);

    if (!file.is_open()) {
        return false;
    }

    file << "{\n";
    file << "  \"name\": \"" << info.name << "\",\n";
    file << "  \"version\": \"" << info.version << "\",\n";
    file << "  \"command\": \"" << info.default_command << "\",\n";
    file << "  \"size\": " << info.size_bytes << ",\n";
    file << "  \"created\": \"" << info.created_at << "\"\n";
    file << "}\n";

    file.close();
    return true;
}

ImageInfo ImageManager::loadManifest(const std::string& image_path) {
    ImageInfo info;
    std::string manifest_file = image_path + "/manifest.json";

    std::ifstream file(manifest_file);
    if (!file.is_open()) {
        return info;
    }

    // Simple JSON parsing (you could use a proper JSON library)
    std::string line;
    while (std::getline(file, line)) {
        if (line.find("\"name\"") != std::string::npos) {
            size_t start = line.find(":") + 1;
            size_t first_quote = line.find("\"", start);
            size_t second_quote = line.find("\"", first_quote + 1);
            info.name = line.substr(first_quote + 1, second_quote - first_quote - 1);
        }
        else if (line.find("\"version\"") != std::string::npos) {
            size_t start = line.find(":") + 1;
            size_t first_quote = line.find("\"", start);
            size_t second_quote = line.find("\"", first_quote + 1);
            info.version = line.substr(first_quote + 1, second_quote - first_quote - 1);
        }
        else if (line.find("\"command\"") != std::string::npos) {
            size_t start = line.find(":") + 1;
            size_t first_quote = line.find("\"", start);
            size_t second_quote = line.find("\"", first_quote + 1);
            info.default_command = line.substr(first_quote + 1, second_quote - first_quote - 1);
        }
        else if (line.find("\"size\"") != std::string::npos) {
            size_t start = line.find(":") + 1;
            size_t comma = line.find(",", start);
            std::string size_str = line.substr(start, comma - start);
            info.size_bytes = std::stoull(size_str);
        }
        else if (line.find("\"created\"") != std::string::npos) {
            size_t start = line.find(":") + 1;
            size_t first_quote = line.find("\"", start);
            size_t second_quote = line.find("\"", first_quote + 1);
            info.created_at = line.substr(first_quote + 1, second_quote - first_quote - 1);
        }
    }

    file.close();
    return info;
}

size_t ImageManager::getDirectorySize(const std::string& path) {
    size_t total = 0;
    std::string cmd = "du -sb " + path + " 2>/dev/null | cut -f1";
    FILE* pipe = popen(cmd.c_str(), "r");

    if (pipe) {
        char buffer[128];
        if (fgets(buffer, sizeof(buffer), pipe) != nullptr) {
            total = std::stoull(buffer);
        }
        pclose(pipe);
    }

    return total;
}