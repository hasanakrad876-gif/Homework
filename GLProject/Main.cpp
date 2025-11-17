

#define _USE_MATH_DEFINES
#include <cmath>
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#include <iostream>
#include <vector>
#include <chrono>
#include <ctime>

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

using namespace std;

// ----------------------------- Configuration -----------------------------
static constexpr float GLOBAL_SCALE = 1.4f;     // overall scene scale
static constexpr int   WINDOW_W = 800;
static constexpr int   WINDOW_H = 600;

// Camera state
glm::vec3 camPosition = glm::vec3(0.0f, 1.6f, 6.0f);
glm::vec3 camFront = glm::vec3(0.0f, 0.0f, -1.0f);
glm::vec3 camUp = glm::vec3(0.0f, 1.0f, 0.0f);

float cameraYaw = -90.0f;
float cameraPitch = 0.0f;
bool  cameraFirstMouse = true;
float cameraLastX = WINDOW_W * 0.5f;
float cameraLastY = WINDOW_H * 0.5f;

float deltaTime = 0.0f;
float lastFrame = 0.0f;

// ----------------------------- Input / Camera -----------------------------
void mouse_callback(GLFWwindow* /*window*/, double xpos, double ypos)
{
    if (cameraFirstMouse) {
        cameraLastX = (float)xpos; cameraLastY = (float)ypos;
        cameraFirstMouse = false;
    }

    float xoffset = (float)xpos - cameraLastX;
    float yoffset = cameraLastY - (float)ypos; // reversed Y (screen coords)
    cameraLastX = (float)xpos; cameraLastY = (float)ypos;

    const float sensitivity = 0.12f;
    xoffset *= sensitivity; yoffset *= sensitivity;

    cameraYaw += xoffset;
    cameraPitch += yoffset;
    if (cameraPitch > 89.0f) cameraPitch = 89.0f;
    if (cameraPitch < -89.0f) cameraPitch = -89.0f;

    glm::vec3 dir;
    dir.x = cos(glm::radians(cameraYaw)) * cos(glm::radians(cameraPitch));
    dir.y = sin(glm::radians(cameraPitch));
    dir.z = sin(glm::radians(cameraYaw)) * cos(glm::radians(cameraPitch));
    camFront = glm::normalize(dir);
}

void processKeyboard(GLFWwindow* window)
{
    const float speed = 3.0f * deltaTime;
    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) camPosition += camFront * speed;
    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) camPosition -= camFront * speed;
    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) camPosition -= glm::normalize(glm::cross(camFront, camUp)) * speed;
    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) camPosition += glm::normalize(glm::cross(camFront, camUp)) * speed;
    if (glfwGetKey(window, GLFW_KEY_SPACE) == GLFW_PRESS) camPosition.y += speed;
    if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) camPosition.y -= speed;
    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS) glfwSetWindowShouldClose(window, true);
}

// ----------------------------- GL Shader Helpers -----------------------------
static GLuint compileShader(GLenum type, const char* src)
{
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint len = 0; glGetShaderiv(s, GL_INFO_LOG_LENGTH, &len);
        std::string log(len, ' ');
        glGetShaderInfoLog(s, len, nullptr, &log[0]);
        std::cerr << "Shader compile error:\n" << log << std::endl;
    }
    return s;
}

static GLuint linkProgram(GLuint vs, GLuint fs)
{
    GLuint p = glCreateProgram();
    glAttachShader(p, vs); glAttachShader(p, fs);
    glLinkProgram(p);
    GLint ok; glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint len = 0; glGetProgramiv(p, GL_INFO_LOG_LENGTH, &len);
        std::string log(len, ' ');
        glGetProgramInfoLog(p, len, nullptr, &log[0]);
        std::cerr << "Program link error:\n" << log << std::endl;
    }
    return p;
}

// ----------------------------- Shaders (simple color) -----------------------------
const char* vs_source = R"glsl(
#version 330 core
layout(location=0) in vec3 aPos;
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
void main() {
    gl_Position = projection * view * model * vec4(aPos, 1.0);
}
)glsl";

const char* fs_source = R"glsl(
#version 330 core
out vec4 FragColor;
uniform vec3 objectColor;
void main() {
    FragColor = vec4(objectColor, 1.0);
}
)glsl";

// ----------------------------- Basic Mesh Type -----------------------------
struct Mesh {
    GLuint VAO = 0, VBO = 0;
    GLsizei count = 0;
    glm::vec3 color = glm::vec3(1.0f);
    glm::mat4 model = glm::mat4(1.0f);

    void create(const std::vector<glm::vec3>& vertices, const glm::vec3& col) {
        color = col;
        count = (GLsizei)vertices.size();
        glGenVertexArrays(1, &VAO);
        glGenBuffers(1, &VBO);
        glBindVertexArray(VAO);
        glBindBuffer(GL_ARRAY_BUFFER, VBO);
        glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(glm::vec3), vertices.data(), GL_STATIC_DRAW);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), (void*)0);
        glEnableVertexAttribArray(0);
        glBindVertexArray(0);
    }

    void setModel(const glm::mat4& m) { model = m; }

    void draw(GLuint program) {
        glUseProgram(program);
        GLint locColor = glGetUniformLocation(program, "objectColor");
        if (locColor >= 0) glUniform3fv(locColor, 1, glm::value_ptr(color));
        GLint locModel = glGetUniformLocation(program, "model");
        if (locModel >= 0) glUniformMatrix4fv(locModel, 1, GL_FALSE, glm::value_ptr(model));
        glBindVertexArray(VAO);
        glDrawArrays(GL_TRIANGLE_FAN, 0, count);
        glBindVertexArray(0);
    }

    void cleanup() {
        if (VBO) glDeleteBuffers(1, &VBO);
        if (VAO) glDeleteVertexArrays(1, &VAO);
    }
};

// ----------------------------- Utility Geometry Generators -----------------------------
// Create a quad as TRIANGLE_FAN (4 verts)
static std::vector<glm::vec3> makeQuad(const glm::vec3& a, const glm::vec3& b, const glm::vec3& c, const glm::vec3& d) {
    return { a, b, c, d };
}

// Create a filled circle (center at origin, in XY plane) as TRIANGLE_FAN
static std::vector<glm::vec3> makeCircle2D(float radius, int segments) {
    std::vector<glm::vec3> verts;
    verts.reserve(segments + 2);
    verts.emplace_back(0.0f, 0.0f, 0.0f); // center
    for (int i = 0; i <= segments; ++i) {
        float a = (float)i / (float)segments * 2.0f * (float)M_PI;
        verts.emplace_back(radius * cosf(a), radius * sinf(a), 0.0f);
    }
    return verts;
}

// ----------------------------- Program entry -----------------------------
int main()
{
    // ---- GLFW / GL init ----
    if (!glfwInit()) { std::cerr << "glfwInit failed\n"; return -1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    GLFWwindow* window = glfwCreateWindow(WINDOW_W, WINDOW_H, "3D Clock (Polished)", nullptr, nullptr);
    if (!window) { std::cerr << "Window creation failed\n"; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) { std::cerr << "Failed to initialize GLAD\n"; return -1; }

    glEnable(GL_DEPTH_TEST);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    // ---- compile shader program ----
    GLuint vs = compileShader(GL_VERTEX_SHADER, vs_source);
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fs_source);
    GLuint program = linkProgram(vs, fs);
    glDeleteShader(vs); glDeleteShader(fs);

    // ---- scene geometry parameters ----
    const float baseW = 1.2f * GLOBAL_SCALE;
    const float baseH = 3.0f * GLOBAL_SCALE;
    const float baseD = 0.6f * GLOBAL_SCALE;
    const float baseY = -1.0f * GLOBAL_SCALE;

    const glm::vec3 C = glm::vec3(0.0f, baseY, 0.0f);

    // base vertices
    const glm::vec3 p0 = C + glm::vec3(baseW / 2, -baseH / 2, baseD / 2);
    const glm::vec3 p1 = C + glm::vec3(-baseW / 2, -baseH / 2, baseD / 2);
    const glm::vec3 p2 = C + glm::vec3(-baseW / 2, baseH / 2, baseD / 2);
    const glm::vec3 p3 = C + glm::vec3(baseW / 2, baseH / 2, baseD / 2);
    const glm::vec3 p4 = C + glm::vec3(baseW / 2, -baseH / 2, -baseD / 2);
    const glm::vec3 p5 = C + glm::vec3(-baseW / 2, -baseH / 2, -baseD / 2);
    const glm::vec3 p6 = C + glm::vec3(-baseW / 2, baseH / 2, -baseD / 2);
    const glm::vec3 p7 = C + glm::vec3(baseW / 2, baseH / 2, -baseD / 2);

    // create base: omit front face so pendulum is visible inside
    Mesh baseBack, baseLeft, baseRight, baseTop, baseBottom;
    baseBack.create(makeQuad(p4, p5, p6, p7), glm::vec3(0.86f, 0.74f, 0.5f));
    baseLeft.create(makeQuad(p1, p5, p6, p2), glm::vec3(0.78f, 0.67f, 0.46f));
    baseRight.create(makeQuad(p0, p4, p7, p3), glm::vec3(0.78f, 0.67f, 0.46f));
    baseTop.create(makeQuad(p3, p2, p6, p7), glm::vec3(0.9f, 0.82f, 0.6f));
    baseBottom.create(makeQuad(p0, p1, p5, p4), glm::vec3(0.6f, 0.52f, 0.35f));

    // cube on top (6 faces)
    const float cubeS = 1.0f * GLOBAL_SCALE;
    const glm::vec3 cubeCenter = glm::vec3(0.0f, baseY + baseH / 2 + cubeS / 2 + 0.03f * GLOBAL_SCALE, 0.0f);
    const glm::vec3 q0 = cubeCenter + glm::vec3(cubeS / 2, -cubeS / 2, cubeS / 2);
    const glm::vec3 q1 = cubeCenter + glm::vec3(-cubeS / 2, -cubeS / 2, cubeS / 2);
    const glm::vec3 q2 = cubeCenter + glm::vec3(-cubeS / 2, cubeS / 2, cubeS / 2);
    const glm::vec3 q3 = cubeCenter + glm::vec3(cubeS / 2, cubeS / 2, cubeS / 2);
    const glm::vec3 q4 = cubeCenter + glm::vec3(cubeS / 2, -cubeS / 2, -cubeS / 2);
    const glm::vec3 q5 = cubeCenter + glm::vec3(-cubeS / 2, -cubeS / 2, -cubeS / 2);
    const glm::vec3 q6 = cubeCenter + glm::vec3(-cubeS / 2, cubeS / 2, -cubeS / 2);
    const glm::vec3 q7 = cubeCenter + glm::vec3(cubeS / 2, cubeS / 2, -cubeS / 2);

    Mesh cubeF, cubeB, cubeL, cubeR, cubeT, cubeBot;
    cubeF.create(makeQuad(q0, q1, q2, q3), glm::vec3(1.0f));
    cubeB.create(makeQuad(q4, q5, q6, q7), glm::vec3(0.95f));
    cubeL.create(makeQuad(q1, q5, q6, q2), glm::vec3(0.98f));
    cubeR.create(makeQuad(q0, q4, q7, q3), glm::vec3(0.98f));
    cubeT.create(makeQuad(q3, q2, q6, q7), glm::vec3(0.96f));
    cubeBot.create(makeQuad(q0, q1, q5, q4), glm::vec3(0.9f));

    // simple pyramid (four triangular faces)
    const glm::vec3 apex = cubeCenter + glm::vec3(0.0f, cubeS / 2 + 0.6f * GLOBAL_SCALE, 0.0f);
    Mesh pyr1, pyr2, pyr3, pyr4;
    pyr1.create(std::vector<glm::vec3>{q2, q3, apex}, glm::vec3(0.8f, 0.3f, 0.2f));
    pyr2.create(std::vector<glm::vec3>{q3, q7, apex}, glm::vec3(0.8f, 0.45f, 0.25f));
    pyr3.create(std::vector<glm::vec3>{q7, q6, apex}, glm::vec3(0.8f, 0.6f, 0.3f));
    pyr4.create(std::vector<glm::vec3>{q6, q2, apex}, glm::vec3(0.8f, 0.75f, 0.35f));

    // face center (front face of cube)
    const glm::vec3 faceCenter = (q0 + q1 + q2 + q3) * 0.25f;
    const float handOffsetZ = 0.03f * GLOBAL_SCALE;

    // hands: local templates (scaled)
    std::vector<glm::vec3> minuteLocal = {
        glm::vec3(-0.02f * GLOBAL_SCALE,  0.02f * GLOBAL_SCALE, 0.0f),
        glm::vec3(0.02f * GLOBAL_SCALE,  0.02f * GLOBAL_SCALE, 0.0f),
        glm::vec3(0.02f * GLOBAL_SCALE, -0.35f * GLOBAL_SCALE, 0.0f),
        glm::vec3(-0.02f * GLOBAL_SCALE, -0.35f * GLOBAL_SCALE, 0.0f)
    };
    std::vector<glm::vec3> hourLocal = {
        glm::vec3(-0.03f * GLOBAL_SCALE,  0.03f * GLOBAL_SCALE, 0.0f),
        glm::vec3(0.03f * GLOBAL_SCALE,  0.03f * GLOBAL_SCALE, 0.0f),
        glm::vec3(0.03f * GLOBAL_SCALE, -0.22f * GLOBAL_SCALE, 0.0f),
        glm::vec3(-0.03f * GLOBAL_SCALE, -0.22f * GLOBAL_SCALE, 0.0f)
    };
    std::vector<glm::vec3> secondLocal = {
        glm::vec3(-0.005f * GLOBAL_SCALE, 0.02f * GLOBAL_SCALE, 0.0f),
        glm::vec3(0.005f * GLOBAL_SCALE, 0.02f * GLOBAL_SCALE, 0.0f),
        glm::vec3(0.005f * GLOBAL_SCALE,-0.45f * GLOBAL_SCALE, 0.0f),
        glm::vec3(-0.005f * GLOBAL_SCALE,-0.45f * GLOBAL_SCALE, 0.0f)
    };

    Mesh minuteMesh, hourMesh, secondMesh;
    minuteMesh.create(minuteLocal, glm::vec3(0.05f));
    hourMesh.create(hourLocal, glm::vec3(0.02f));
    secondMesh.create(secondLocal, glm::vec3(1.0f, 0.0f, 0.0f));

    // ticks (12 markers)
    std::vector<Mesh> ticks;
    ticks.reserve(12);
    for (int i = 0; i < 12; ++i) {
        std::vector<glm::vec3> t = {
            glm::vec3(-0.015f * GLOBAL_SCALE, 0.48f * GLOBAL_SCALE, 0.02f * GLOBAL_SCALE),
            glm::vec3(0.015f * GLOBAL_SCALE, 0.48f * GLOBAL_SCALE, 0.02f * GLOBAL_SCALE),
            glm::vec3(0.015f * GLOBAL_SCALE, 0.40f * GLOBAL_SCALE, 0.02f * GLOBAL_SCALE),
            glm::vec3(-0.015f * GLOBAL_SCALE, 0.40f * GLOBAL_SCALE, 0.02f * GLOBAL_SCALE)
        };
        Mesh m; m.create(t, glm::vec3(0.0f));
        ticks.push_back(m);
    }

    // Pendulum rod (vertical thin rectangle in local coordinates)
    std::vector<glm::vec3> pendulumRodLocal = {
        glm::vec3(-0.03f * GLOBAL_SCALE, -0.05f * GLOBAL_SCALE, 0.0f),
        glm::vec3(0.03f * GLOBAL_SCALE, -0.05f * GLOBAL_SCALE, 0.0f),
        glm::vec3(0.03f * GLOBAL_SCALE, -0.9f * GLOBAL_SCALE, 0.0f),
        glm::vec3(-0.03f * GLOBAL_SCALE, -0.9f * GLOBAL_SCALE, 0.0f)
    };
    Mesh pendulumRod; pendulumRod.create(pendulumRodLocal, glm::vec3(0.25f, 0.25f, 0.25f));

    // Pendulum bob (filled circle) created centered at origin in XY-plane,
    // we will transform it with the same pendulum model matrix and then
    // translate downward to the rod end.
    const float bobRadius = 0.07f * GLOBAL_SCALE;
    Mesh pendulumBob;
    pendulumBob.create(makeCircle2D(bobRadius, 36), glm::vec3(0.2f, 0.2f, 0.2f));

    // Projection matrix (perspective)
    glm::mat4 projection = glm::perspective(glm::radians(45.0f), (float)WINDOW_W / (float)WINDOW_H, 0.1f, 100.0f);
    glUseProgram(program);
    GLint locProj = glGetUniformLocation(program, "projection");
    if (locProj >= 0) glUniformMatrix4fv(locProj, 1, GL_FALSE, glm::value_ptr(projection));

    // -------------- Main Loop --------------
    while (!glfwWindowShouldClose(window)) {
        float currentFrame = (float)glfwGetTime();
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        processKeyboard(window);

        // ----- real system time with sub-second precision -----
        auto now_tp = std::chrono::system_clock::now();
        time_t tt = std::chrono::system_clock::to_time_t(now_tp);
#if defined(_WIN32)
        tm local_tm;
        localtime_s(&local_tm, &tt);
#else
        tm local_tm;
        localtime_r(&tt, &local_tm);
#endif
        auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now_tp.time_since_epoch()) % 1000;
        const float seconds_real = local_tm.tm_sec + ms.count() / 1000.0f;
        const float minutes_real = local_tm.tm_min + seconds_real / 60.0f;
        const float hours_real = (local_tm.tm_hour % 12) + minutes_real / 60.0f;

        // ----- render preparation -----
        glClearColor(0.09f, 0.09f, 0.12f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        // view matrix
        glm::mat4 view = glm::lookAt(camPosition, camPosition + camFront, camUp);
        glUseProgram(program);
        GLint locView = glGetUniformLocation(program, "view");
        if (locView >= 0) glUniformMatrix4fv(locView, 1, GL_FALSE, glm::value_ptr(view));

        glm::mat4 I(1.0f);

        // draw base (front omitted to show pendulum inside)
        baseBack.setModel(I); baseBack.draw(program);
        baseLeft.setModel(I); baseLeft.draw(program);
        baseRight.setModel(I); baseRight.draw(program);
        baseTop.setModel(I); baseTop.draw(program);
        baseBottom.setModel(I); baseBottom.draw(program);

        // cube + pyramid
        cubeF.setModel(I); cubeF.draw(program);
        cubeB.setModel(I); cubeB.draw(program);
        cubeL.setModel(I); cubeL.draw(program);
        cubeR.setModel(I); cubeR.draw(program);
        cubeT.setModel(I); cubeT.draw(program);
        cubeBot.setModel(I); cubeBot.draw(program);

        pyr1.setModel(I); pyr1.draw(program);
        pyr2.setModel(I); pyr2.draw(program);
        pyr3.setModel(I); pyr3.draw(program);
        pyr4.setModel(I); pyr4.draw(program);

        // draw ticks
        for (int i = 0; i < 12; ++i) {
            float ang = -i * (2.0f * (float)M_PI / 12.0f);
            glm::mat4 M(1.0f);
            M = glm::translate(M, faceCenter);
            M = glm::rotate(M, ang, glm::vec3(0.0f, 0.0f, 1.0f));
            ticks[i].setModel(M);
            ticks[i].draw(program);
        }

        // ----- hands: compute angles from system time -----
        const float angSec = -seconds_real * (2.0f * (float)M_PI / 60.0f);
        const float angMin = -minutes_real * (2.0f * (float)M_PI / 60.0f);
        const float angHour = -hours_real * (2.0f * (float)M_PI / 12.0f);

        glm::mat4 mSec(1.0f);
        mSec = glm::translate(mSec, faceCenter + glm::vec3(0.0f, 0.0f, handOffsetZ));
        mSec = glm::rotate(mSec, angSec, glm::vec3(0, 0, 1));
        secondMesh.setModel(mSec); secondMesh.draw(program);

        glm::mat4 mMin(1.0f);
        mMin = glm::translate(mMin, faceCenter + glm::vec3(0.0f, 0.0f, handOffsetZ + 0.005f));
        mMin = glm::rotate(mMin, angMin, glm::vec3(0, 0, 1));
        minuteMesh.setModel(mMin); minuteMesh.draw(program);

        glm::mat4 mHour(1.0f);
        mHour = glm::translate(mHour, faceCenter + glm::vec3(0.0f, 0.0f, handOffsetZ + 0.01f));
        mHour = glm::rotate(mHour, angHour, glm::vec3(0, 0, 1));
        hourMesh.setModel(mHour); hourMesh.draw(program);

        // ----------------- Pendulum (side-to-side) -----------------
        // Pivot: attached directly to the bottom center of the cube
        const glm::vec3 pendulumPivot = cubeCenter + glm::vec3(0.0f, -cubeS * 0.5f, 0.0f);


        double t_seconds = std::chrono::duration_cast<std::chrono::milliseconds>(now_tp.time_since_epoch()).count() / 1000.0;
        const float pendFrequency = 1.0f / 60.0f;        
        const float pendRange = 0.30f;               
        const float extraSpeedMult = 3.0f;              
        float pendAngle = sinf(2.0f * (float)M_PI * pendFrequency * (float)t_seconds * extraSpeedMult) * pendRange;

        // Build pendulum model matrix: pivot -> rotate -> move rod/bob down
        glm::mat4 pendModel(1.0f);
        pendModel = glm::translate(pendModel, pendulumPivot);
        pendModel = glm::rotate(pendModel, pendAngle, glm::vec3(0.0f, 0.0f, 1.0f)); // side-to-side about Z
        pendModel = glm::translate(pendModel, -pendulumPivot);


        glm::mat4 rodModel = pendModel;
        rodModel = glm::translate(rodModel, glm::vec3(0.0f, -0.25f * GLOBAL_SCALE, 0.0f));
        pendulumRod.setModel(rodModel);
        pendulumRod.draw(program);

        // bob: place at the end of the rod
        glm::mat4 bobModel = pendModel;
        const float bobDistance = 0.9f * GLOBAL_SCALE; // distance from pivot to bob center (approx)
        bobModel = glm::translate(bobModel, glm::vec3(0.0f, -bobDistance, 0.0f));
        pendulumBob.setModel(bobModel);
        pendulumBob.draw(program);

        // ---- buffer swap and event polling ----
        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    // Cleanup (GPU resources)
    baseBack.cleanup(); baseLeft.cleanup(); baseRight.cleanup(); baseTop.cleanup(); baseBottom.cleanup();
    cubeF.cleanup(); cubeB.cleanup(); cubeL.cleanup(); cubeR.cleanup(); cubeT.cleanup(); cubeBot.cleanup();
    pyr1.cleanup(); pyr2.cleanup(); pyr3.cleanup(); pyr4.cleanup();
    for (auto& m : ticks) m.cleanup();
    minuteMesh.cleanup(); hourMesh.cleanup(); secondMesh.cleanup();
    pendulumRod.cleanup(); pendulumBob.cleanup();

    glDeleteProgram(program);
    glfwTerminate();
    return 0;
}



