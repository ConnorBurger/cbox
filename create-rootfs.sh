#!/bin/bash

set -e

ROOTFS_DIR="./rootfs"

echo "🏗️  Creating minimal root filesystem in $ROOTFS_DIR"

# Create directory structure
echo "📁 Creating directory structure..."
mkdir -p $ROOTFS_DIR/{bin,lib,lib64,proc,dev,etc,usr/{bin,lib,lib64}}

# Copy bash and its dependencies
echo "📦 Copying bash..."
cp /bin/bash $ROOTFS_DIR/bin/

# Copy essential utilities
for cmd in ls ps cat echo mkdir touch rm; do
    if [ -f /bin/$cmd ]; then
        echo "📦 Copying $cmd..."
        cp /bin/$cmd $ROOTFS_DIR/bin/
    elif [ -f /usr/bin/$cmd ]; then
        echo "📦 Copying $cmd..."
        cp /usr/bin/$cmd $ROOTFS_DIR/usr/bin/
    fi
done

# Function to copy library dependencies
copy_deps() {
    local binary=$1
    echo "  📚 Copying dependencies for $binary..."
    
    ldd $binary 2>/dev/null | grep -o '/[^ ]*' | while read lib; do
        if [ -f "$lib" ]; then
            # Determine target directory
            if [[ $lib == /lib64/* ]]; then
                target_dir="$ROOTFS_DIR/lib64"
            elif [[ $lib == /usr/lib/* ]]; then
                target_dir="$ROOTFS_DIR/usr/lib"
            else
                target_dir="$ROOTFS_DIR/lib"
            fi
            
            mkdir -p $target_dir
            
            # Copy if not already there
            if [ ! -f "$target_dir/$(basename $lib)" ]; then
                cp $lib $target_dir/
            fi
        fi
    done
}

# Copy dependencies for all binaries
echo "📚 Copying library dependencies..."
for binary in $ROOTFS_DIR/bin/* $ROOTFS_DIR/usr/bin/*; do
    if [ -f "$binary" ]; then
        copy_deps $binary
    fi
done

# Create essential device nodes
echo "🔧 Creating device nodes..."
sudo mknod -m 666 $ROOTFS_DIR/dev/null c 1 3 2>/dev/null || true
sudo mknod -m 666 $ROOTFS_DIR/dev/zero c 1 5 2>/dev/null || true
sudo mknod -m 666 $ROOTFS_DIR/dev/random c 1 8 2>/dev/null || true

echo "✅ Root filesystem created successfully!"
echo "📊 Size:"
du -sh $ROOTFS_DIR
echo ""
echo "📂 Structure:"
tree -L 2 $ROOTFS_DIR || ls -la $ROOTFS_DIR
