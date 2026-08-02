#pragma once

#include <memory>

#include "jsfluid/app_config.hpp"
#include "jsfluid/cpu_solver.hpp"
#include "viewer/renderer_gl.hpp"

struct GLFWwindow;

namespace jsfluid::viewer
{

class App final
{
public:
    explicit App(AppConfig config);
    ~App();

    App(const App &) = delete;
    App &operator=(const App &) = delete;
    App(App &&) = delete;
    App &operator=(App &&) = delete;

    int Run();

private:
    void initialize();
    void shutdown() noexcept;
    void simulateStep();
    void applyInput();
    void onKey(int key, int action);
    void onMouseButton(int button, int action);
    void onCursor(double x, double y) noexcept;

    static App &fromWindow(GLFWwindow* window);
    static void errorCallback(int code, const char* description);
    static void keyCallback(GLFWwindow* window, int key, int scanCode, int action, int modifiers);
    static void mouseButtonCallback(GLFWwindow* window, int button, int action, int modifiers);
    static void cursorCallback(GLFWwindow* window, double x, double y);
    static void windowSizeCallback(GLFWwindow* window, int width, int height);
    static void framebufferSizeCallback(GLFWwindow* window, int width, int height);

    AppConfig mConfig;
    CpuSolver mSolver;
    GLFWwindow* mpWindow{};
    std::unique_ptr<Renderer> moRenderer;
    bool mGlfwInitialized{};
    int mWindowWidth{512};
    int mWindowHeight{512};
    int mFramebufferWidth{512};
    int mFramebufferHeight{512};
    bool mLeftMouseDown{};
    bool mRightMouseDown{};
    bool mPreviousCursorValid{};
    double mCursorX{};
    double mCursorY{};
    double mPreviousCursorX{};
    double mPreviousCursorY{};
    VisualizationMode mVisualizationMode{VisualizationMode::SmoothDensity};
};

}  // namespace jsfluid::viewer
