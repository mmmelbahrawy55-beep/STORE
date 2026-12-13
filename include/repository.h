#pragma once
#include "store.h"
#include <functional>
namespace stockflow {
struct StaleView : RuleError { using RuleError::RuleError; };
class Repository {
    struct FileLock;
    std::unique_ptr<FileLock> lock_;
    std::string directory_;
    std::unique_ptr<Store> demo_, real_;
    void save(const std::string& shop,const Store& store);
public:
    static std::string newPresentationDirectory(const std::string& parent);
    explicit Repository(const std::string& directory);
    ~Repository();
    const Store& read(const std::string& shop) const;
    int update(const std::string& shop,int expectedRevision,const std::function<int(Store&)>& action);
};
}
