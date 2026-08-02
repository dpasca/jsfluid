#include "viewer/app.hpp"

#include <glad/gl.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>

namespace jsfluid::viewer
{
namespace
{

constexpr const char* windowTitle = "JSFluid | Left: move | Right: generate | V: view | C: clear";

const char* openGlString(const unsigned int name)
{
    const auto* value = glGetString(name);
    return value == nullptr ? "unavailable" : reinterpret_cast<const char*>(value);
}

}  // namespace

App::App(AppConfig config)
    : mConfig(std::move(config)), mSolver(mConfig.width, mConfig.height, mConfig.solver)
{
    try
    {
        initialize();
    }
    catch (...)
    {
        shutdown();
        throw;
    }
}

App::~App()
{
    shutdown();
}

void App::initialize()
{
    glfwSetErrorCallback(errorCallback);
    if (glfwInit() != GLFW_TRUE)
    {
        throw std::runtime_error("GLFW initialization failed");
    }
    mGlfwInitialized = true;

#if defined(__APPLE__)
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 1);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#else
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
#endif
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SCALE_FRAMEBUFFER, GLFW_TRUE);
#if defined(JSFLUID_DEBUG_OPENGL)
    glfwWindowHint(GLFW_OPENGL_DEBUG_CONTEXT, GLFW_TRUE);
#endif

    mpWindow = glfwCreateWindow(mWindowWidth, mWindowHeight, windowTitle, nullptr, nullptr);
    if (mpWindow == nullptr)
    {
        throw std::runtime_error(
            "GLFW could not create the required forward-compatible OpenGL core context");
    }

    glfwSetWindowUserPointer(mpWindow, this);
    glfwSetKeyCallback(mpWindow, keyCallback);
    glfwSetMouseButtonCallback(mpWindow, mouseButtonCallback);
    glfwSetCursorPosCallback(mpWindow, cursorCallback);
    glfwSetWindowSizeCallback(mpWindow, windowSizeCallback);
    glfwSetFramebufferSizeCallback(mpWindow, framebufferSizeCallback);
    glfwMakeContextCurrent(mpWindow);
    glfwSwapInterval(mConfig.verticalSync ? 1 : 0);

    const int loadedVersion = gladLoadGL(glfwGetProcAddress);
    if (loadedVersion == 0)
    {
        throw std::runtime_error("GLAD could not load the OpenGL entry points from GLFW");
    }
    if (GLAD_VERSION_MAJOR(loadedVersion) < 3 ||
        (GLAD_VERSION_MAJOR(loadedVersion) == 3 && GLAD_VERSION_MINOR(loadedVersion) < 3))
    {
        throw std::runtime_error("the created context does not expose the required OpenGL 3.3 API");
    }

    const int contextMajor = glfwGetWindowAttrib(mpWindow, GLFW_CONTEXT_VERSION_MAJOR);
    const int contextMinor = glfwGetWindowAttrib(mpWindow, GLFW_CONTEXT_VERSION_MINOR);
    const int contextProfile = glfwGetWindowAttrib(mpWindow, GLFW_OPENGL_PROFILE);
    if (contextProfile != GLFW_OPENGL_CORE_PROFILE || contextMajor < 3 ||
        (contextMajor == 3 && contextMinor < 3))
    {
        throw std::runtime_error(
            "GLFW created a context that does not satisfy the OpenGL 3.3 core contract");
    }

    glfwGetWindowSize(mpWindow, &mWindowWidth, &mWindowHeight);
    glfwGetFramebufferSize(mpWindow, &mFramebufferWidth, &mFramebufferHeight);
    glfwGetCursorPos(mpWindow, &mCursorX, &mCursorY);

    std::cout << "OpenGL vendor: " << openGlString(GL_VENDOR) << '\n'
              << "OpenGL renderer: " << openGlString(GL_RENDERER) << '\n'
              << "OpenGL version: " << openGlString(GL_VERSION) << '\n'
              << "GLSL version: " << openGlString(GL_SHADING_LANGUAGE_VERSION) << '\n'
              << "Context contract: " << contextMajor << '.' << contextMinor << " core"
              << (mConfig.verticalSync ? ", vsync on" : ", vsync off") << '\n'
              << "Simulation pacing: " << mConfig.updatesPerSecond
              << " updates/s, numerical dt: " << mConfig.solver.timeStep << '\n';

    moRenderer = std::make_unique<Renderer>(mSolver.Grid());
}

void App::shutdown() noexcept
{
    moRenderer.reset();
    if (mpWindow != nullptr)
    {
        glfwDestroyWindow(mpWindow);
        mpWindow = nullptr;
    }
    if (mGlfwInitialized)
    {
        glfwTerminate();
        mGlfwInitialized = false;
    }
}

int App::Run()
{
    using Clock = std::chrono::steady_clock;
    auto previousTime = Clock::now();
    double accumulator = 0.0;
    constexpr std::size_t maximumCatchUpSteps = 5;
    const double fixedUpdateInterval = 1.0 / static_cast<double>(mConfig.updatesPerSecond);

    while (glfwWindowShouldClose(mpWindow) == GLFW_FALSE)
    {
        glfwPollEvents();
        const auto currentTime = Clock::now();
        const double elapsed = std::chrono::duration<double>(currentTime - previousTime).count();
        previousTime = currentTime;
        accumulator += std::clamp(elapsed, 0.0,
                                  fixedUpdateInterval * static_cast<double>(maximumCatchUpSteps));

        std::size_t steps = 0;
        while (accumulator >= fixedUpdateInterval && steps < maximumCatchUpSteps)
        {
            simulateStep();
            accumulator -= fixedUpdateInterval;
            ++steps;
        }
        if (steps == maximumCatchUpSteps && accumulator >= fixedUpdateInterval)
        {
            accumulator = std::fmod(accumulator, fixedUpdateInterval);
        }

        moRenderer->Render(mSolver, mVisualizationMode, mFramebufferWidth, mFramebufferHeight);
        glfwSwapBuffers(mpWindow);
    }
    return 0;
}

void App::simulateStep()
{
    applyInput();
    mSolver.Step();
}

void App::applyInput()
{
    if (!mLeftMouseDown && !mRightMouseDown)
    {
        mPreviousCursorValid = false;
        return;
    }

    if (!mPreviousCursorValid)
    {
        mPreviousCursorX = mCursorX;
        mPreviousCursorY = mCursorY;
        mPreviousCursorValid = true;
    }

    const double previousX = mPreviousCursorX;
    const double previousY = mPreviousCursorY;
    mPreviousCursorX = mCursorX;
    mPreviousCursorY = mCursorY;

    if (mWindowWidth <= 0 || mWindowHeight <= 0)
    {
        return;
    }
    const double normalizedX = mCursorX / static_cast<double>(mWindowWidth);
    const double normalizedY =
        (static_cast<double>(mWindowHeight) - mCursorY) / static_cast<double>(mWindowHeight);
    if (normalizedX < 0.0 || normalizedX >= 1.0 || normalizedY < 0.0 || normalizedY >= 1.0)
    {
        return;
    }

    const auto sampleX =
        static_cast<std::size_t>(normalizedX * static_cast<double>(mSolver.Grid().Width() + 2));
    const auto sampleY =
        static_cast<std::size_t>(normalizedY * static_cast<double>(mSolver.Grid().Height() + 2));
    if (!mSolver.Grid().IsInterior(sampleX, sampleY))
    {
        return;
    }

    const bool controlPressed = glfwGetKey(mpWindow, GLFW_KEY_LEFT_CONTROL) == GLFW_PRESS ||
                                glfwGetKey(mpWindow, GLFW_KEY_RIGHT_CONTROL) == GLFW_PRESS;
    const float timeStep = mConfig.solver.timeStep;
    if (mRightMouseDown || (mLeftMouseDown && controlPressed))
    {
        mSolver.AddDensity(sampleX, sampleY, mConfig.sourceDensity * timeStep);
    }
    else if (mLeftMouseDown)
    {
        const float horizontal =
            mConfig.force * static_cast<float>(mCursorX - previousX) * timeStep;
        const float vertical = mConfig.force * static_cast<float>(previousY - mCursorY) * timeStep;
        mSolver.AddVelocity(sampleX, sampleY, horizontal, vertical);
    }
}

void App::onKey(const int key, const int action)
{
    if (action != GLFW_PRESS)
    {
        return;
    }
    switch (key)
    {
        case GLFW_KEY_C:
            mSolver.Clear();
            break;
        case GLFW_KEY_V:
            if (mVisualizationMode == VisualizationMode::FlatDensity)
            {
                mVisualizationMode = VisualizationMode::SmoothDensity;
            }
            else if (mVisualizationMode == VisualizationMode::SmoothDensity)
            {
                mVisualizationMode = VisualizationMode::Velocity;
            }
            else
            {
                mVisualizationMode = VisualizationMode::FlatDensity;
            }
            break;
        case GLFW_KEY_ESCAPE:
        case GLFW_KEY_Q:
            glfwSetWindowShouldClose(mpWindow, GLFW_TRUE);
            break;
        default:
            break;
    }
}

void App::onMouseButton(const int button, const int action)
{
    const bool pressed = action == GLFW_PRESS;
    if (button == GLFW_MOUSE_BUTTON_LEFT)
    {
        mLeftMouseDown = pressed;
    }
    else if (button == GLFW_MOUSE_BUTTON_RIGHT)
    {
        mRightMouseDown = pressed;
    }
    else
    {
        return;
    }
    glfwGetCursorPos(mpWindow, &mCursorX, &mCursorY);
    mPreviousCursorX = mCursorX;
    mPreviousCursorY = mCursorY;
    mPreviousCursorValid = mLeftMouseDown || mRightMouseDown;
}

void App::onCursor(const double x, const double y) noexcept
{
    mCursorX = x;
    mCursorY = y;
}

App &App::fromWindow(GLFWwindow* window)
{
    auto* app = static_cast<App*>(glfwGetWindowUserPointer(window));
    if (app == nullptr)
    {
        throw std::runtime_error("GLFW callback has no JSFluid application state");
    }
    return *app;
}

void App::errorCallback(const int code, const char* description)
{
    std::cerr << "GLFW error " << code << ": "
              << (description == nullptr ? "no description" : description) << '\n';
}

void App::keyCallback(GLFWwindow* window, const int key, const int scanCode, const int action,
                      const int modifiers)
{
    static_cast<void>(scanCode);
    static_cast<void>(modifiers);
    fromWindow(window).onKey(key, action);
}

void App::mouseButtonCallback(GLFWwindow* window, const int button, const int action,
                              const int modifiers)
{
    static_cast<void>(modifiers);
    fromWindow(window).onMouseButton(button, action);
}

void App::cursorCallback(GLFWwindow* window, const double x, const double y)
{
    fromWindow(window).onCursor(x, y);
}

void App::windowSizeCallback(GLFWwindow* window, const int width, const int height)
{
    auto &app = fromWindow(window);
    app.mWindowWidth = width;
    app.mWindowHeight = height;
}

void App::framebufferSizeCallback(GLFWwindow* window, const int width, const int height)
{
    auto &app = fromWindow(window);
    app.mFramebufferWidth = width;
    app.mFramebufferHeight = height;
}

}  // namespace jsfluid::viewer
