#define _GNU_SOURCE
#define _FILE_OFFSET_BITS 64
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <linux/msdos_fs.h>
#include <linux/magic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/statfs.h>
#include <sys/statvfs.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <kni.h>
#include <sni.h>

enum { FLAGS, FILE_SIZE, MODIFIED, DIR_SIZE, TREE_SIZE, TOTAL, AVAILABLE, USED };
enum { CREATE, MKDIR, DELETE, RENAME, TRUNCATE, SET_READABLE, SET_WRITABLE, SET_HIDDEN };
enum { EXISTS = 1, DIRECTORY = 2, READABLE = 4, WRITABLE = 8, HIDDEN = 16 };

static int root_fd = -1;
static int fat_attributes;

int pm_file_init(const char *app_dir) {
    struct statfs filesystem;
    int app_fd;
    if (root_fd >= 0) return 1;
    app_fd = open(app_dir, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (app_fd < 0) return 0;
    if (mkdirat(app_fd, "data", 0777) == 0 || errno == EEXIST) {
        root_fd = openat(app_fd, "data", O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    }
    close(app_fd);
    if (root_fd >= 0 && fstatfs(root_fd, &filesystem) == 0) {
        fat_attributes = filesystem.f_type == MSDOS_SUPER_MAGIC;
    }
    return root_fd >= 0;
}

static void throw_io(int error) {
    KNI_ThrowNew("java/io/IOException", strerror(error));
}

static int valid_component(const char *name) {
    return *name && strcmp(name, ".") != 0 && strcmp(name, "..") != 0 &&
           strpbrk(name, "/\\:") == NULL;
}

static int read_path(jobject array, char *path, size_t capacity) {
    jsize length;
    if (KNI_IsNullHandle(array)) {
        errno = EINVAL;
        return 0;
    }
    length = KNI_GetArrayLength(array);
    if (length < 0 || (size_t)length >= capacity) {
        errno = ENAMETOOLONG;
        return 0;
    }
    if (length) KNI_GetRawArrayRegion(array, 0, length, (jbyte *)path);
    if (memchr(path, 0, length)) {
        errno = EINVAL;
        return 0;
    }
    path[length] = 0;
    return 1;
}

/* Pin each directory as it is walked. No symlink is followed, even if a
 * directory entry changes between checking a name and operating on it. */
static int locate(char *path, const char **leaf) {
    char *component = path, *slash;
    int fd;
    if (root_fd < 0) {
        errno = ENODEV;
        return -1;
    }
    fd = fcntl(root_fd, F_DUPFD_CLOEXEC, 3);
    if (fd < 0) return -1;
    if (!*path) {
        *leaf = ".";
        return fd;
    }
    while ((slash = strchr(component, '/')) != NULL) {
        int next, error;
        *slash = 0;
        if (!valid_component(component)) {
            close(fd);
            errno = EINVAL;
            return -1;
        }
        next = openat(fd, component, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        error = errno;
        close(fd);
        if (next < 0) {
            errno = error;
            return -1;
        }
        fd = next;
        component = slash + 1;
    }
    if (!valid_component(component)) {
        close(fd);
        errno = EINVAL;
        return -1;
    }
    *leaf = component;
    return fd;
}

static int supported_type(const struct stat *st) {
    return S_ISREG(st->st_mode) || S_ISDIR(st->st_mode);
}

static int stat_target(int parent, const char *name, struct stat *st) {
    if (fstatat(parent, name, st, AT_SYMLINK_NOFOLLOW) < 0) return -1;
    if (!supported_type(st)) {
        errno = S_ISLNK(st->st_mode) ? ELOOP : EACCES;
        return -1;
    }
    return 0;
}

static int open_target(int parent, const char *name, int flags, mode_t mode) {
    struct stat st;
    int fd = openat(parent, name, flags | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK, mode);
    if (fd < 0) return -1;
    if (fstat(fd, &st) < 0) {
        int error = errno;
        close(fd);
        errno = error;
        return -1;
    }
    if (supported_type(&st)) return fd;
    close(fd);
    errno = EACCES;
    return -1;
}

static int hidden_file(int parent, const char *name) {
    unsigned int attributes;
    int fd, result;
    if (name[0] == '.' && name[1]) return 1;
    if (!fat_attributes) return 0;
    fd = open_target(parent, name, O_RDONLY, 0);
    if (fd < 0) return 0;
    result = ioctl(fd, FAT_IOCTL_GET_ATTRIBUTES, &attributes) == 0 &&
             (attributes & ATTR_HIDDEN) != 0;
    close(fd);
    return result;
}

static jlong directory_size(int parent, const char *name, int recursive) {
    int fd = openat(parent, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    DIR *directory;
    struct dirent *entry;
    jlong size = 0;
    int error = 0;
    if (fd < 0) return -1;
    directory = fdopendir(fd);
    if (!directory) {
        error = errno;
        close(fd);
        errno = error;
        return -1;
    }
    for (;;) {
        struct stat st;
        jlong value = 0;
        errno = 0;
        entry = readdir(directory);
        if (!entry) {
            error = errno;
            break;
        }
        if (!valid_component(entry->d_name)) continue;
        if (fstatat(fd, entry->d_name, &st, AT_SYMLINK_NOFOLLOW) < 0) {
            if (errno == ENOENT) continue;
            error = errno;
            break;
        }
        if (S_ISREG(st.st_mode)) value = st.st_size;
        if (recursive && S_ISDIR(st.st_mode)) value = directory_size(fd, entry->d_name, 1);
        if (value < 0) {
            error = errno;
            break;
        }
        size += value;
    }
    closedir(directory);
    if (error) {
        errno = error;
        return -1;
    }
    return size;
}

static jlong query(int parent, const char *name, int field) {
    struct stat st;
    struct statvfs space;
    if (field >= TOTAL) {
        if (fstatvfs(root_fd, &space) < 0) return -1;
        if (field == TOTAL) return (jlong)space.f_blocks * space.f_frsize;
        if (field == AVAILABLE) return (jlong)space.f_bavail * space.f_frsize;
        return (jlong)(space.f_blocks - space.f_bfree) * space.f_frsize;
    }
    if (stat_target(parent, name, &st) < 0) {
        if (errno == ENOENT || errno == ENOTDIR) {
            if (field == FLAGS || field == MODIFIED) return 0;
            if (field == FILE_SIZE || field == DIR_SIZE || field == TREE_SIZE) errno = 0;
        }
        return -1;
    }
    switch (field) {
    case FLAGS:
        return EXISTS | (S_ISDIR(st.st_mode) ? DIRECTORY : 0) |
               (st.st_mode & 0444 ? READABLE : 0) | (st.st_mode & 0222 ? WRITABLE : 0) |
               (hidden_file(parent, name) ? HIDDEN : 0);
    case FILE_SIZE:
        if (S_ISREG(st.st_mode)) return st.st_size;
        errno = EISDIR;
        return -1;
    case MODIFIED:
        return (jlong)st.st_mtime * 1000;
    default:
        return directory_size(parent, name, field == TREE_SIZE);
    }
}

static unsigned char *list_entries(int parent, const char *name, int include_hidden, size_t *length) {
    int fd = openat(parent, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    DIR *directory;
    unsigned char *entries = NULL;
    size_t capacity = 0;
    int error = 0;
    *length = 0;
    if (fd < 0) return NULL;
    directory = fdopendir(fd);
    if (!directory) {
        error = errno;
        close(fd);
        errno = error;
        return NULL;
    }
    for (;;) {
        struct stat st;
        struct dirent *entry;
        size_t bytes, needed;
        errno = 0;
        entry = readdir(directory);
        if (!entry) {
            error = errno;
            break;
        }
        if (!valid_component(entry->d_name)) continue;
        if (fstatat(fd, entry->d_name, &st, AT_SYMLINK_NOFOLLOW) < 0) {
            if (errno == ENOENT) continue;
            error = errno;
            break;
        }
        if (!supported_type(&st) || (!include_hidden && hidden_file(fd, entry->d_name))) continue;
        bytes = strlen(entry->d_name);
        needed = *length + bytes + 2;
        if (needed > (size_t)INT_MAX / 2) {
            error = ENOMEM;
            break;
        }
        if (needed > capacity) {
            unsigned char *next;
            capacity = needed < 256 ? 256 : needed * 2;
            next = realloc(entries, capacity);
            if (!next) {
                error = ENOMEM;
                break;
            }
            entries = next;
        }
        memcpy(entries + *length, entry->d_name, bytes);
        *length += bytes;
        if (S_ISDIR(st.st_mode)) entries[(*length)++] = '/';
        entries[(*length)++] = 0;
    }
    closedir(directory);
    if (error) {
        free(entries);
        entries = NULL;
    }
    errno = error;
    return entries;
}

static int rename_entry(int parent, const char *name, const char *new_name) {
    struct stat st;
#ifdef SYS_renameat2
    if (syscall(SYS_renameat2, parent, name, parent, new_name, 1 /* RENAME_NOREPLACE */) == 0) return 0;
    if (errno != ENOSYS && errno != EINVAL && errno != EOPNOTSUPP) return -1;
#endif
    if (fstatat(parent, new_name, &st, AT_SYMLINK_NOFOLLOW) == 0) {
        errno = EEXIST;
        return -1;
    }
    if (errno != ENOENT) return -1;
    return renameat(parent, name, parent, new_name);
}

static int change(int parent, const char *name, int op, const char *new_name, jlong value) {
    struct stat st;
    int fd, result, error;
    if (!strcmp(name, ".")) {
        errno = EACCES;
        return -1;
    }
    if (op == MKDIR) return mkdirat(parent, name, 0777);
    if (op == CREATE) {
        fd = open_target(parent, name, O_WRONLY | O_CREAT | O_EXCL, 0666);
        return fd < 0 ? -1 : close(fd);
    }
    if (stat_target(parent, name, &st) < 0) return -1;
    if (op == DELETE) return unlinkat(parent, name, S_ISDIR(st.st_mode) ? AT_REMOVEDIR : 0);
    if (op == RENAME) return rename_entry(parent, name, new_name);
    if (op == TRUNCATE && !S_ISREG(st.st_mode)) {
        errno = EISDIR;
        return -1;
    }
    if (op == SET_HIDDEN && !fat_attributes) return 0;
    fd = open_target(parent, name, op == TRUNCATE ? O_WRONLY : O_RDONLY, 0);
    if (fd < 0) return -1;
    result = fstat(fd, &st);
    if (result == 0) {
        if (op == TRUNCATE) {
            result = value < st.st_size ? ftruncate(fd, (off_t)value) : 0;
        } else if (op == SET_HIDDEN) {
            unsigned int attributes;
            result = ioctl(fd, FAT_IOCTL_GET_ATTRIBUTES, &attributes);
            if (result == 0) {
                attributes = value ? attributes | ATTR_HIDDEN : attributes & ~ATTR_HIDDEN;
                result = ioctl(fd, FAT_IOCTL_SET_ATTRIBUTES, &attributes);
            }
        } else {
            mode_t bits = op == SET_WRITABLE ? 0222 : 0444;
            mode_t mode = st.st_mode & 0777;
            result = fchmod(fd, value ? mode | (bits & 0600) : mode & ~bits);
        }
    }
    error = errno;
    close(fd);
    errno = error;
    return result;
}

static off_t end_position(int fd, mode_t required_access) {
    struct stat st;
    if (fstat(fd, &st) < 0) return -1;
    if (!S_ISREG(st.st_mode)) {
        errno = EISDIR;
        return -1;
    }
    if (required_access && !(st.st_mode & required_access)) {
        errno = EACCES;
        return -1;
    }
    return st.st_size;
}

#define FILE_NATIVE(method) KNIDECL(com_sun_midp_io_j2me_file_Protocol_##method)

KNIEXPORT KNI_RETURNTYPE_LONG FILE_NATIVE(query0) {
    char path[PATH_MAX];
    const char *leaf;
    int field = KNI_GetParameterAsInt(2), parent, error;
    jlong result = -1;
    KNI_StartHandles(1);
    KNI_DeclareHandle(path_arg);
    KNI_GetParameterAsObject(1, path_arg);
    if (read_path(path_arg, path, sizeof(path)) && (parent = locate(path, &leaf)) >= 0) {
        errno = 0;
        result = query(parent, leaf, field);
        error = errno;
        close(parent);
    } else {
        error = errno;
        if (error == ENOENT || error == ENOTDIR) {
            if (field == FLAGS || field == MODIFIED) result = 0;
            error = 0;
        }
    }
    if (result < 0 && error) throw_io(error);
    KNI_EndHandles();
    KNI_ReturnLong(result);
}

KNIEXPORT KNI_RETURNTYPE_OBJECT FILE_NATIVE(list0) {
    char path[PATH_MAX];
    const char *leaf;
    int parent, error;
    size_t length;
    unsigned char *entries;
    KNI_StartHandles(2);
    KNI_DeclareHandle(path_arg);
    KNI_DeclareHandle(result);
    KNI_GetParameterAsObject(1, path_arg);
    if (read_path(path_arg, path, sizeof(path)) && (parent = locate(path, &leaf)) >= 0) {
        entries = list_entries(parent, leaf, KNI_GetParameterAsBoolean(2), &length);
        error = errno;
        close(parent);
        if (error) {
            throw_io(error);
        } else {
            SNI_NewArray(SNI_BYTE_ARRAY, (jint)length, result);
            if (KNI_IsNullHandle(result)) KNI_ThrowNew("java/lang/OutOfMemoryError", NULL);
            else if (length) KNI_SetRawArrayRegion(result, 0, (jint)length, (jbyte *)entries);
        }
        free(entries);
    } else {
        throw_io(errno);
    }
    KNI_EndHandlesAndReturnObject(result);
}

KNIEXPORT KNI_RETURNTYPE_VOID FILE_NATIVE(change0) {
    char path[PATH_MAX], new_name[NAME_MAX + 1];
    const char *leaf;
    int op = KNI_GetParameterAsInt(2), parent, error;
    KNI_StartHandles(2);
    KNI_DeclareHandle(path_arg);
    KNI_DeclareHandle(name_arg);
    KNI_GetParameterAsObject(1, path_arg);
    KNI_GetParameterAsObject(3, name_arg);
    if (op == RENAME && (!read_path(name_arg, new_name, sizeof(new_name)) ||
                         !valid_component(new_name))) {
        throw_io(EINVAL);
    } else if (read_path(path_arg, path, sizeof(path)) && (parent = locate(path, &leaf)) >= 0) {
        int result = change(parent, leaf, op, new_name, KNI_GetParameterAsLong(4));
        error = errno;
        close(parent);
        if (result < 0) throw_io(error);
    } else {
        throw_io(errno);
    }
    KNI_EndHandles();
    KNI_ReturnVoid();
}

KNIEXPORT KNI_RETURNTYPE_INT FILE_NATIVE(open0) {
    char path[PATH_MAX];
    const char *leaf;
    int parent, fd = -1, error, writing = KNI_GetParameterAsBoolean(2);
    jlong offset = KNI_GetParameterAsLong(3);
    KNI_StartHandles(1);
    KNI_DeclareHandle(path_arg);
    KNI_GetParameterAsObject(1, path_arg);
    if (read_path(path_arg, path, sizeof(path)) && (parent = locate(path, &leaf)) >= 0) {
        fd = open_target(parent, leaf, writing ? O_WRONLY : O_RDONLY, 0);
        error = errno;
        close(parent);
        if (fd >= 0) {
            off_t end = end_position(fd, writing ? 0222 : 0444);
            if (end < 0 || (writing && lseek(fd, offset < end ? (off_t)offset : end, SEEK_SET) < 0)) {
                error = errno;
                close(fd);
                fd = -1;
            }
        }
    } else {
        error = errno;
    }
    if (fd < 0) throw_io(error);
    KNI_EndHandles();
    KNI_ReturnInt(fd);
}

KNIEXPORT KNI_RETURNTYPE_INT FILE_NATIVE(read0) {
    jbyte buffer[4096];
    int fd = KNI_GetParameterAsInt(1);
    jint offset = KNI_GetParameterAsInt(3), length = KNI_GetParameterAsInt(4);
    ssize_t count;
    KNI_StartHandles(1);
    KNI_DeclareHandle(data);
    KNI_GetParameterAsObject(2, data);
    if (length > (jint)sizeof(buffer)) length = sizeof(buffer);
    do {
        count = read(fd, buffer, length);
    } while (count < 0 && errno == EINTR);
    if (count < 0) throw_io(errno);
    if (count > 0) KNI_SetRawArrayRegion(data, offset, (jint)count, buffer);
    KNI_EndHandles();
    KNI_ReturnInt(count > 0 ? (jint)count : -1);
}

KNIEXPORT KNI_RETURNTYPE_VOID FILE_NATIVE(write0) {
    jbyte buffer[4096];
    int fd = KNI_GetParameterAsInt(1);
    jint offset = KNI_GetParameterAsInt(3), length = KNI_GetParameterAsInt(4);
    KNI_StartHandles(1);
    KNI_DeclareHandle(data);
    KNI_GetParameterAsObject(2, data);
    while (length > 0) {
        jint chunk = length < (jint)sizeof(buffer) ? length : (jint)sizeof(buffer);
        ssize_t count;
        KNI_GetRawArrayRegion(data, offset, chunk, buffer);
        do {
            count = write(fd, buffer, chunk);
        } while (count < 0 && errno == EINTR);
        if (count <= 0) {
            throw_io(count < 0 ? errno : EIO);
            break;
        }
        offset += (jint)count;
        length -= (jint)count;
    }
    KNI_EndHandles();
    KNI_ReturnVoid();
}

KNIEXPORT KNI_RETURNTYPE_LONG FILE_NATIVE(position0) {
    int fd = KNI_GetParameterAsInt(1), op = KNI_GetParameterAsInt(4);
    jlong amount = KNI_GetParameterAsLong(2), result = 0;
    off_t end = end_position(fd, 0);
    off_t current = end < 0 ? -1 : lseek(fd, 0, SEEK_CUR);
    if (current < 0) {
        throw_io(errno);
    } else if (op == 2) {
        if (current > end && lseek(fd, end, SEEK_SET) < 0) throw_io(errno);
    } else if (current < end) {
        result = end - current;
        if (op == 1) {
            if (amount < result) result = amount;
            if (lseek(fd, (off_t)result, SEEK_CUR) < 0) throw_io(errno);
        }
    }
    KNI_ReturnLong(result);
}

KNIEXPORT KNI_RETURNTYPE_VOID FILE_NATIVE(flush0) {
    int result, fd = KNI_GetParameterAsInt(1);
    do {
        result = fsync(fd);
    } while (result < 0 && errno == EINTR);
    if (result < 0) throw_io(errno);
    KNI_ReturnVoid();
}

KNIEXPORT KNI_RETURNTYPE_VOID FILE_NATIVE(close0) {
    if (close(KNI_GetParameterAsInt(1)) < 0) throw_io(errno);
    KNI_ReturnVoid();
}
