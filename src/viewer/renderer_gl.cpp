#include "viewer/renderer_gl.hpp"

#include <glad/gl.h>

#include <algorithm>
#include <array>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace jsfluid::viewer
{
namespace
{

constexpr std::string_view densityVertexShader = R"GLSL(#version 330 core
out vec2 textureCoordinate;

void main() {
    const vec2 positions[3] = vec2[3](
        vec2(-1.0, -1.0),
        vec2( 3.0, -1.0),
        vec2(-1.0,  3.0)
    );
    gl_Position = vec4(positions[gl_VertexID], 0.0, 1.0);
    textureCoordinate = positions[gl_VertexID] * 0.5 + 0.5;
}
)GLSL";

constexpr std::string_view densityFragmentShader = R"GLSL(#version 330 core
uniform sampler2D densityTexture;
uniform int visualizationMode;

in vec2 textureCoordinate;
out vec4 outputColor;

void main() {
    if (visualizationMode == 0) {
        ivec2 dimensions = textureSize(densityTexture, 0);
        ivec2 cell = clamp(ivec2(floor(textureCoordinate * vec2(dimensions))),
                           ivec2(0), dimensions - ivec2(1));
        float density = texelFetch(densityTexture, cell, 0).r;
        vec3 color = vec3(0.0, density, 0.0);
        if (cell.x == 0 || cell.y == 0) {
            color.r += 0.4;
        } else if (cell.x == dimensions.x - 1 || cell.y == dimensions.y - 1) {
            color.b += 0.4;
        }
        outputColor = vec4(color, 1.0);
    } else {
        float density = texture(densityTexture, textureCoordinate).r;
        outputColor = vec4(vec3(density), 1.0);
    }
}
)GLSL";

constexpr std::string_view velocityVertexShader = R"GLSL(#version 330 core
layout(location = 0) in vec2 position;

void main() {
    gl_Position = vec4(position * 2.0 - 1.0, 0.0, 1.0);
}
)GLSL";

constexpr std::string_view velocityFragmentShader = R"GLSL(#version 330 core
out vec4 outputColor;

void main() {
    outputColor = vec4(1.0);
}
)GLSL";

std::string shaderLog(const unsigned int object, const bool program)
{
    int length{};
    if (program)
    {
        glGetProgramiv(object, GL_INFO_LOG_LENGTH, &length);
    }
    else
    {
        glGetShaderiv(object, GL_INFO_LOG_LENGTH, &length);
    }
    if (length <= 1)
    {
        return {};
    }
    std::vector<char> log(static_cast<std::size_t>(length), '\0');
    int written{};
    if (program)
    {
        glGetProgramInfoLog(object, length, &written, log.data());
    }
    else
    {
        glGetShaderInfoLog(object, length, &written, log.data());
    }
    return std::string(log.data(), static_cast<std::size_t>(std::max(written, 0)));
}

unsigned int compileShader(const unsigned int type, const std::string_view source,
                           const std::string_view label)
{
    const unsigned int shader = glCreateShader(type);
    if (shader == 0)
    {
        throw std::runtime_error("OpenGL could not allocate the " + std::string(label));
    }
    const char* sourcePointer = source.data();
    const int sourceLength = static_cast<int>(source.size());
    glShaderSource(shader, 1, &sourcePointer, &sourceLength);
    glCompileShader(shader);

    int compiled{};
    glGetShaderiv(shader, GL_COMPILE_STATUS, &compiled);
    if (compiled == GL_FALSE)
    {
        const std::string log = shaderLog(shader, false);
        glDeleteShader(shader);
        throw std::runtime_error(std::string(label) + " compilation failed:\n" + log);
    }
    return shader;
}

unsigned int createProgram(const std::string_view vertexSource,
                           const std::string_view fragmentSource, const std::string_view label)
{
    const unsigned int vertex =
        compileShader(GL_VERTEX_SHADER, vertexSource, std::string(label) + " vertex shader");
    unsigned int fragment{};
    try
    {
        fragment = compileShader(GL_FRAGMENT_SHADER, fragmentSource,
                                 std::string(label) + " fragment shader");
    }
    catch (...)
    {
        glDeleteShader(vertex);
        throw;
    }

    const unsigned int program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    glLinkProgram(program);
    glDetachShader(program, vertex);
    glDetachShader(program, fragment);
    glDeleteShader(vertex);
    glDeleteShader(fragment);

    int linked{};
    glGetProgramiv(program, GL_LINK_STATUS, &linked);
    if (linked == GL_FALSE)
    {
        const std::string log = shaderLog(program, true);
        glDeleteProgram(program);
        throw std::runtime_error(std::string(label) + " program linking failed:\n" + log);
    }
    return program;
}

}  // namespace

Renderer::Renderer(const FluidGrid &grid) : mGrid(grid)
{
    mDensityProgram = createProgram(densityVertexShader, densityFragmentShader, "density");
    try
    {
        mVelocityProgram = createProgram(velocityVertexShader, velocityFragmentShader, "velocity");
        mDensitySamplerLocation = glGetUniformLocation(mDensityProgram, "densityTexture");
        mDensityModeLocation = glGetUniformLocation(mDensityProgram, "visualizationMode");
        if (mDensitySamplerLocation < 0 || mDensityModeLocation < 0)
        {
            throw std::runtime_error("density shader uniforms were optimized away or not found");
        }

        glGenVertexArrays(1, &mDensityVertexArray);
        glGenVertexArrays(1, &mVelocityVertexArray);
        glGenBuffers(1, &mVelocityBuffer);
        glGenTextures(1, &mDensityTexture);

        glBindTexture(GL_TEXTURE_2D, mDensityTexture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, static_cast<int>(mGrid.Width() + 2),
                     static_cast<int>(mGrid.Height() + 2), 0, GL_RED, GL_FLOAT, nullptr);

        const std::size_t vertexFloatCount = mGrid.Width() * mGrid.Height() * 4;
        mVelocityVertices.reserve(vertexFloatCount);
        mVelocityBufferCapacityBytes = vertexFloatCount * sizeof(float);
        glBindVertexArray(mVelocityVertexArray);
        glBindBuffer(GL_ARRAY_BUFFER, mVelocityBuffer);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(mVelocityBufferCapacityBytes),
                     nullptr, GL_DYNAMIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * static_cast<int>(sizeof(float)),
                              nullptr);

        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glBindVertexArray(0);
        glBindTexture(GL_TEXTURE_2D, 0);
        checkOpenGlErrors();
    }
    catch (...)
    {
        if (mDensityTexture != 0)
        {
            glDeleteTextures(1, &mDensityTexture);
        }
        if (mVelocityBuffer != 0)
        {
            glDeleteBuffers(1, &mVelocityBuffer);
        }
        if (mVelocityVertexArray != 0)
        {
            glDeleteVertexArrays(1, &mVelocityVertexArray);
        }
        if (mDensityVertexArray != 0)
        {
            glDeleteVertexArrays(1, &mDensityVertexArray);
        }
        if (mVelocityProgram != 0)
        {
            glDeleteProgram(mVelocityProgram);
        }
        glDeleteProgram(mDensityProgram);
        mDensityProgram = 0;
        throw;
    }
}

Renderer::~Renderer()
{
    if (mDensityTexture != 0)
    {
        glDeleteTextures(1, &mDensityTexture);
    }
    if (mVelocityBuffer != 0)
    {
        glDeleteBuffers(1, &mVelocityBuffer);
    }
    if (mVelocityVertexArray != 0)
    {
        glDeleteVertexArrays(1, &mVelocityVertexArray);
    }
    if (mDensityVertexArray != 0)
    {
        glDeleteVertexArrays(1, &mDensityVertexArray);
    }
    if (mVelocityProgram != 0)
    {
        glDeleteProgram(mVelocityProgram);
    }
    if (mDensityProgram != 0)
    {
        glDeleteProgram(mDensityProgram);
    }
}

void Renderer::Render(const CpuSolver &solver, const VisualizationMode mode,
                      const int framebufferWidth, const int framebufferHeight)
{
    if (framebufferWidth <= 0 || framebufferHeight <= 0)
    {
        return;
    }
    glViewport(0, 0, framebufferWidth, framebufferHeight);
    glClearColor(0.0F, 0.0F, 0.0F, 1.0F);
    glClear(GL_COLOR_BUFFER_BIT);
    glDisable(GL_BLEND);

    if (mode == VisualizationMode::Velocity)
    {
        renderVelocity(solver);
    }
    else
    {
        renderDensity(solver, mode);
    }
    checkOpenGlErrors();
}

void Renderer::renderDensity(const CpuSolver &solver, const VisualizationMode mode)
{
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, mDensityTexture);
    const int filter = mode == VisualizationMode::SmoothDensity ? GL_LINEAR : GL_NEAREST;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, static_cast<int>(mGrid.Width() + 2),
                    static_cast<int>(mGrid.Height() + 2), GL_RED, GL_FLOAT,
                    solver.Density().data());

    glUseProgram(mDensityProgram);
    glUniform1i(mDensitySamplerLocation, 0);
    glUniform1i(mDensityModeLocation, mode == VisualizationMode::FlatDensity ? 0 : 1);
    glBindVertexArray(mDensityVertexArray);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void Renderer::renderVelocity(const CpuSolver &solver)
{
    mVelocityVertices.clear();
    const float horizontalScale = 1.0F / static_cast<float>(mGrid.Width() + 2);
    const float verticalScale = 1.0F / static_cast<float>(mGrid.Height() + 2);
    for (std::size_t y = 1; y <= mGrid.Height(); ++y)
    {
        for (std::size_t x = 1; x <= mGrid.Width(); ++x)
        {
            const float originX = (static_cast<float>(x) - 0.5F) * horizontalScale;
            const float originY = (static_cast<float>(y) - 0.5F) * verticalScale;
            mVelocityVertices.push_back(originX);
            mVelocityVertices.push_back(originY);
            mVelocityVertices.push_back(originX + solver.VelocityXAt(x, y));
            mVelocityVertices.push_back(originY + solver.VelocityYAt(x, y));
        }
    }

    const std::size_t bytes = mVelocityVertices.size() * sizeof(float);
    if (bytes > mVelocityBufferCapacityBytes)
    {
        mVelocityBufferCapacityBytes = bytes;
        glBindBuffer(GL_ARRAY_BUFFER, mVelocityBuffer);
        glBufferData(GL_ARRAY_BUFFER, static_cast<GLsizeiptr>(mVelocityBufferCapacityBytes),
                     nullptr, GL_DYNAMIC_DRAW);
    }
    else
    {
        glBindBuffer(GL_ARRAY_BUFFER, mVelocityBuffer);
    }
    glBufferSubData(GL_ARRAY_BUFFER, 0, static_cast<GLsizeiptr>(bytes), mVelocityVertices.data());
    glUseProgram(mVelocityProgram);
    glBindVertexArray(mVelocityVertexArray);
    glDrawArrays(GL_LINES, 0, static_cast<int>(mVelocityVertices.size() / 2));
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}

void Renderer::checkOpenGlErrors() const
{
#if defined(JSFLUID_DEBUG_OPENGL)
    std::ostringstream errors;
    bool foundError = false;
    for (unsigned int error = glGetError(); error != GL_NO_ERROR; error = glGetError())
    {
        foundError = true;
        errors << "  0x" << std::hex << std::uppercase << error << '\n';
    }
    if (foundError)
    {
        throw std::runtime_error("OpenGL reported error(s):\n" + errors.str());
    }
#endif
}

}  // namespace jsfluid::viewer
