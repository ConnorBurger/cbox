#pragma once

#include <string>
#include <vector>
#include <map>

struct ImageInfo {
    std::string name;
    std::string version;
    std::string default_command;
    size_t size_bytes;
    std::string created_at;
};

class ImageManager {
public:
    ImageManager();

    // Build an image from a spec file
    bool buildImage(const std::string& spec_file);

    // List all available images
    std::vector<ImageInfo> listImages();

    // Get rootfs path for an image
    std::string getImageRootfs(const std::string& image_name);

    // Check if image exists
    bool imageExists(const std::string& image_name);

    // Get default command for image
    std::string getImageCommand(const std::string& image_name);

    // Delete an image
    bool deleteImage(const std::string& image_name);

private:
    std::string images_dir_;

    bool createImageFromDirectory(const std::string& source_dir,
                                   const std::string& image_name,
                                   const std::string& default_cmd);
    bool saveManifest(const std::string& image_path, const ImageInfo& info);
    ImageInfo loadManifest(const std::string& image_path);
    void copyDirectory(const std::string& source, const std::string& dest);
    size_t getDirectorySize(const std::string& path);
};