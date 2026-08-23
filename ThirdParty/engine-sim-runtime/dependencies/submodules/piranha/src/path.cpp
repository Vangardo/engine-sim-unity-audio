#include "../include/path.h"

#include "../include/memory_tracker.h"

#include <filesystem>
#include <system_error>

piranha::Path::Path(const std::string &path) {
    m_path = nullptr;
    setPath(path);
}

piranha::Path::Path(const char *path) {
    m_path = nullptr;
    setPath(std::string(path));
}

piranha::Path::Path(const Path &path) {
    m_path = TRACK(new std::filesystem::path);
    *m_path = path.getNativePath();
}

piranha::Path::Path() {
    m_path = nullptr;
}

piranha::Path::Path(const std::filesystem::path &path) {
    m_path = TRACK(new std::filesystem::path);
    *m_path = path;
}

piranha::Path::~Path() {
    if (m_path != nullptr) delete FTRACK(m_path);
}

std::string piranha::Path::toString() const {
    return m_path->string();
}

void piranha::Path::setPath(const std::string &path) {
    if (m_path != nullptr) delete FTRACK(m_path);

    m_path = TRACK(new std::filesystem::path(path));
}

bool piranha::Path::operator==(const Path &path) const {
    std::error_code error;
    const bool equivalent = std::filesystem::equivalent(
        this->getNativePath(), path.getNativePath(), error);
    return !error
        ? equivalent
        : this->getNativePath().lexically_normal()
            == path.getNativePath().lexically_normal();
}

piranha::Path piranha::Path::append(const Path &path) const {
    return Path(getNativePath() / path.getNativePath());
}

void piranha::Path::getParentPath(Path *path) const {
    path->m_path = TRACK(new std::filesystem::path);
    *path->m_path = m_path->parent_path();
}

const piranha::Path &piranha::Path::operator=(const Path &b) {
    if (m_path != nullptr) delete FTRACK(m_path);

    m_path = TRACK(new std::filesystem::path);
    *m_path = b.getNativePath();

    return *this;
}

std::string piranha::Path::getExtension() const {
    return m_path->extension().string();
}

std::string piranha::Path::getStem() const {
    return m_path->stem().string();
}

bool piranha::Path::isAbsolute() const {
    return m_path->is_absolute();
}

bool piranha::Path::exists() const {
    return std::filesystem::exists(*m_path);
}
