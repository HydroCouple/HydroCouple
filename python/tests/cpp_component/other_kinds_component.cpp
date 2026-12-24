// Component libraries that provide something other than a model component,
// for the loader tests. Built from the bindings' own C++ fixtures:
//
//   (default)                a workflow component;
//   -DHC_KIND_FACTORY        an adapted-output factory component, which the
//                            loader names and declines.

#include "binding_test_fixtures.h"
#include "hydrocouplecomponentabi.h"

#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace HydroCouple;
using namespace HydroCouple::Python::Testing;

namespace {

/// The IComponentInfo members, the same for every kind.
template <typename Interface>
class InfoBase : public QuietIdentity<Interface>
{
public:
    explicit InfoBase(std::string id) : QuietIdentity<Interface>(std::move(id)) {}

    [[nodiscard]] std::string libraryFilePath() const override { return m_libraryPath; }
    void setLibraryFilePath(const std::string &filePath) override { m_libraryPath = filePath; }
    [[nodiscard]] std::string iconFilePath() const override { return {}; }
    [[nodiscard]] std::string developer() const override { return "HydroCouple loader test"; }
    [[nodiscard]] std::vector<std::string> documentation() const override { return {}; }
    [[nodiscard]] std::string license() const override { return "MIT"; }
    [[nodiscard]] std::string copyright() const override { return "2026 Caleb Buahin"; }
    [[nodiscard]] std::string url() const override { return "https://hydrocouple.org"; }
    [[nodiscard]] std::string email() const override { return {}; }
    [[nodiscard]] std::string version() const override { return "2.0.0"; }
    [[nodiscard]] std::set<std::string> tags() const override { return {"test"}; }

private:
    std::string m_libraryPath;
};

#if defined(HC_KIND_FACTORY)

class FactoryInfo final : public InfoBase<IAdaptedOutputFactoryComponentInfo>
{
public:
    FactoryInfo() : InfoBase<IAdaptedOutputFactoryComponentInfo>("fixture-factory-info") {}

    [[nodiscard]] std::unique_ptr<IAdaptedOutputFactoryComponent> createComponentInstance() override
    {
        return nullptr;
    }
};

#else

class WorkflowInfo final : public InfoBase<IWorkflowComponentInfo>
{
public:
    WorkflowInfo() : InfoBase<IWorkflowComponentInfo>("fixture-workflow-info") {}

    [[nodiscard]] std::unique_ptr<IWorkflowComponent> createComponentInstance() override
    {
        return std::make_unique<FixtureWorkflow>();
    }
};

#endif

} // namespace

#if defined(HC_KIND_FACTORY)
HYDROCOUPLE_DECLARE_COMPONENT(FactoryInfo)
#else
HYDROCOUPLE_DECLARE_COMPONENT(WorkflowInfo)
#endif
