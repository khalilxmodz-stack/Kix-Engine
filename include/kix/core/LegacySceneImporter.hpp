#pragma once
#include "kix/core/SceneDocument.hpp"
#include <string>
namespace kix {
class LegacySceneImporter {
public:
    static bool import07Scene(const std::string& source,SceneDocument& output,std::string* error=nullptr);
};
} // namespace kix
