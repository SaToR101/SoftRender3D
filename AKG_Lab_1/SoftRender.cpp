#define NOMINMAX 
#include <windows.h>
#include <commdlg.h>
#include <vector>
#include <cmath>
#include <string>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <limits> 

#pragma comment(lib, "Comdlg32.lib")


int screenWidth = 800;
int screenHeight = 600;
const float PI = 3.14159265359f;

struct Vec3 {
    float x, y, z;
    Vec3 normalize() const {
        float len = std::sqrt(x * x + y * y + z * z);
        if (len < 1e-5f) return { 0,0,0 };
        return { x / len, y / len, z / len };
    }
};

Vec3 operator+(const Vec3& a, const Vec3& b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
Vec3 operator-(const Vec3& a, const Vec3& b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
Vec3 operator*(const Vec3& a, float s) { return { a.x * s, a.y * s, a.z * s }; }
Vec3 operator+=(Vec3& a, const Vec3& b) { a.x += b.x; a.y += b.y; a.z += b.z; return a; }

Vec3 cross(const Vec3& a, const Vec3& b) {
    return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}
float dot(const Vec3& a, const Vec3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }

struct Vec4 { float x, y, z, w; };

Vec4 operator+(const Vec4& a, const Vec4& b) { return { a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w }; }
Vec4 operator-(const Vec4& a, const Vec4& b) { return { a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w }; }
Vec4 operator*(const Vec4& a, float s) { return { a.x * s, a.y * s, a.z * s, a.w * s }; }

Vec4 Lerp(const Vec4& a, const Vec4& b, float t) {
    return a + (b - a) * t;
}

struct Vertex {
    Vec4 posClip;  // Позиция на экране (для обрезки и отрисовки)
    Vec3 posWorld; // Реальная позиция в 3D мире (для расчета света)
    Vec3 normal;   // Вектор нормали (куда смотрит эта точка)
};

// Функция для интерполяции (смешивания) всех данных новой вершины при отсечении
Vertex LerpVertex(const Vertex& a, const Vertex& b, float t) {
    Vertex res;
    res.posClip = Lerp(a.posClip, b.posClip, t);
    res.posWorld = a.posWorld + (b.posWorld - a.posWorld) * t;
    res.normal = (a.normal + (b.normal - a.normal) * t).normalize(); // Нормаль тоже плавно смешивается!
    return res;
}

struct Matrix4 { float m[4][4]; };

Vec4 MultiplyMV(const Matrix4& M, const Vec4& V) {
    return {
        M.m[0][0] * V.x + M.m[0][1] * V.y + M.m[0][2] * V.z + M.m[0][3] * V.w,
        M.m[1][0] * V.x + M.m[1][1] * V.y + M.m[1][2] * V.z + M.m[1][3] * V.w,
        M.m[2][0] * V.x + M.m[2][1] * V.y + M.m[2][2] * V.z + M.m[2][3] * V.w,
        M.m[3][0] * V.x + M.m[3][1] * V.y + M.m[3][2] * V.z + M.m[3][3] * V.w
    };
}

Matrix4 MultiplyMM(const Matrix4& A, const Matrix4& B) {
    Matrix4 R = { 0 };
    for (int i = 0; i < 4; i++)
        for (int j = 0; j < 4; j++)
            R.m[i][j] = A.m[i][0] * B.m[0][j] + A.m[i][1] * B.m[1][j] + A.m[i][2] * B.m[2][j] + A.m[i][3] * B.m[3][j];
    return R;
}

Matrix4 LookAt(Vec3 eye, Vec3 target, Vec3 up) {
    Vec3 zAxis = (eye - target).normalize();
    Vec3 xAxis = cross(up, zAxis).normalize();
    Vec3 yAxis = cross(zAxis, xAxis);
    return {
        xAxis.x, xAxis.y, xAxis.z, -dot(xAxis, eye),
        yAxis.x, yAxis.y, yAxis.z, -dot(yAxis, eye),
        zAxis.x, zAxis.y, zAxis.z, -dot(zAxis, eye),
        0,       0,       0,       1
    };
}

Matrix4 Perspective(float fov, float aspect, float znear, float zfar) {
    float tanHalf = std::tan(fov / 2.0f);
    Matrix4 res = { 0 };
    res.m[0][0] = 1.0f / (aspect * tanHalf);
    res.m[1][1] = 1.0f / tanHalf;
    res.m[2][2] = zfar / (znear - zfar);
    res.m[2][3] = (znear * zfar) / (znear - zfar);
    res.m[3][2] = -1.0f;
    return res;
}

struct Face { int v[3]; };
std::vector<Vec3> modelVertices;
std::vector<Face> modelFaces;
std::vector<Vec3> modelNormals;

void NormalizeModel() {
    if (modelVertices.empty()) return;

    Vec3 minB = { std::numeric_limits<float>::max(), std::numeric_limits<float>::max(), std::numeric_limits<float>::max() };
    Vec3 maxB = { std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest(), std::numeric_limits<float>::lowest() };

    for (const auto& v : modelVertices) {
        if (v.x < minB.x) minB.x = v.x; if (v.x > maxB.x) maxB.x = v.x;
        if (v.y < minB.y) minB.y = v.y; if (v.y > maxB.y) maxB.y = v.y;
        if (v.z < minB.z) minB.z = v.z; if (v.z > maxB.z) maxB.z = v.z;
    }

    Vec3 center = (minB + maxB) * 0.5f;
    float sizeX = maxB.x - minB.x;
    float sizeY = maxB.y - minB.y;
    float sizeZ = maxB.z - minB.z;
    float maxDim = std::max(sizeX, std::max(sizeY, sizeZ));
    if (maxDim == 0) maxDim = 1.0f;

    float scale = 4.0f / maxDim;
    for (auto& v : modelVertices) {
        v = (v - center) * scale;
    }
}

void CalculateNormals() {
    // Выделяем память под нормали (столько же, сколько вершин) и заполняем нулями
    modelNormals.assign(modelVertices.size(), { 0, 0, 0 });

    // Проходим по всем треугольникам
    for (const auto& face : modelFaces) {
        Vec3 v0 = modelVertices[face.v[0]];
        Vec3 v1 = modelVertices[face.v[1]];
        Vec3 v2 = modelVertices[face.v[2]];

        // Находим перпендикуляр (нормаль) именно этого треугольника
        Vec3 normal = cross(v1 - v0, v2 - v0).normalize();

        // ПРИБАВЛЯЕМ эту нормаль к каждой из 3-х вершин треугольника
        modelNormals[face.v[0]] += normal;
        modelNormals[face.v[1]] += normal;
        modelNormals[face.v[2]] += normal;
    }

    // Проходим по всем вершинам и нормализуем (усредняем) получившиеся векторы
    for (auto& n : modelNormals) {
        n = n.normalize();
    }
}

bool LoadObj(const std::string& filename) {
    modelVertices.clear();
    modelFaces.clear();
    std::ifstream file(filename);
    if (!file.is_open()) return false;

    std::string line;
    while (std::getline(file, line)) {
        if (line.substr(0, 2) == "v ") {
            std::stringstream ss(line.substr(2));
            Vec3 v; ss >> v.x >> v.y >> v.z;
            modelVertices.push_back(v);
        }
        else if (line.substr(0, 2) == "f ") {
            std::stringstream ss(line.substr(2));
            Face f;
            for (int i = 0; i < 3; i++) {
                std::string s; ss >> s;
                f.v[i] = std::stoi(s.substr(0, s.find('/'))) - 1;
            }
            modelFaces.push_back(f);
        }
    }
    NormalizeModel();
    CalculateNormals();
    return true;
}

std::string OpenFileDialog(HWND owner) {
    OPENFILENAMEA ofn = { 0 };
    char szFile[260] = { 0 };
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = owner;
    ofn.lpstrFile = szFile;
    ofn.nMaxFile = sizeof(szFile);
    ofn.lpstrFilter = "OBJ Model\0*.obj\0All Files\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST;
    if (GetOpenFileNameA(&ofn) == TRUE) return std::string(ofn.lpstrFile);
    return "";
}
uint32_t* pixelBuffer = nullptr;
float* zBuffer = nullptr;
float cameraYaw = 0.0f;
float cameraPitch = 0.0f;
float cameraDist = 5.0f;
int currentLab = 1;
bool lightDirMobility = true;
Vec3 lightDir = { 0.0f, 0.0f, 1.0f };
Vec3 cameraTarget = { 0, 0, 0 };
POINT lastMousePos;


void DrawLine(int x0, int y0, int x1, int y1, uint32_t color) {
    if ((x0 < 0 && x1 < 0) || (x0 >= screenWidth && x1 >= screenWidth) ||
        (y0 < 0 && y1 < 0) || (y0 >= screenHeight && y1 >= screenHeight)) return;

    int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy, e2;

    while (true) {
        if (x0 >= 0 && x0 < screenWidth && y0 >= 0 && y0 < screenHeight)
            pixelBuffer[y0 * screenWidth + x0] = color;

        if (x0 == x1 && y0 == y1) break;
        e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

void DrawTriangle(Vertex v0, Vertex v1, Vertex v2, uint32_t flatColor, Vec3 camPos) {
    // Вытаскиваем экранные координаты (x, y) и глубину (z)
    Vec3 p0 = { v0.posClip.x, v0.posClip.y, v0.posClip.z };
    Vec3 p1 = { v1.posClip.x, v1.posClip.y, v1.posClip.z };
    Vec3 p2 = { v2.posClip.x, v2.posClip.y, v2.posClip.z };

    int minX = std::max(0, (int)std::min({ p0.x, p1.x, p2.x }));
    int minY = std::max(0, (int)std::min({ p0.y, p1.y, p2.y }));
    int maxX = std::min(screenWidth - 1, (int)std::max({ p0.x, p1.x, p2.x }));
    int maxY = std::min(screenHeight - 1, (int)std::max({ p0.y, p1.y, p2.y }));

    auto EdgeFunction = [](const Vec3& a, const Vec3& b, const Vec3& c) {
        return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
        };

    float area = EdgeFunction(p0, p1, p2);
    if (area == 0) return;

    for (int y = minY; y <= maxY; y++) {
        for (int x = minX; x <= maxX; x++) {
            Vec3 p = { (float)x, (float)y, 0 };

            float w0 = EdgeFunction(p1, p2, p);
            float w1 = EdgeFunction(p2, p0, p);
            float w2 = EdgeFunction(p0, p1, p);

            if ((w0 >= 0 && w1 >= 0 && w2 >= 0) || (w0 <= 0 && w1 <= 0 && w2 <= 0)) {
                w0 /= area; w1 /= area; w2 /= area;

                float currentDepth = w0 * p0.z + w1 * p1.z + w2 * p2.z;
                int index = y * screenWidth + x;

                if (currentDepth < zBuffer[index]) {
                    zBuffer[index] = currentDepth;

                    // --- ЛАБА 2: Просто заливка (Flat Shading) ---
                    if (currentLab == 2) {
                        pixelBuffer[index] = flatColor;
                    }
                    // --- ЛАБА 3: Затенение по ФОНГУ (Per-Pixel Lighting) ---
                    else if (currentLab >= 3) {
                        // 1. ИНТЕРПОЛЯЦИЯ: Узнаем точную 3D-позицию и нормаль для ЭТОГО пикселя
                        Vec3 fragPos = v0.posWorld * w0 + v1.posWorld * w1 + v2.posWorld * w2;
                        Vec3 fragNorm = (v0.normal * w0 + v1.normal * w1 + v2.normal * w2).normalize();

                        // 2. Вектора: Свет (L) и Взгляд (V)
                        Vec3 L = lightDir.normalize();
                        Vec3 V = (camPos - fragPos).normalize();

                        //Vec3 baseColor = { 220.0f, 100.0f, 50.0f };
                        Vec3 baseColor = { 50.0f, 100.0f, 220.0f };

                        // КОМПОНЕНТА 1: Фоновое освещение (Ambient)
                        float ambientStrength = 0.3f; // Всегда есть 10% света
                        Vec3 ambient = baseColor * ambientStrength;

                        // КОМПОНЕНТА 2: Рассеянный свет (Diffuse)
                        float diff = std::max(0.0f, dot(fragNorm, L));
                        Vec3 diffuse = baseColor * diff;

                        // КОМПОНЕНТА 3: БЛИК (Specular)
                        float specularStrength = 0.8f; // Сила блика
                        int shininess = 64;            // Коэффициент гладкости (чем больше, тем меньше и четче блик)

                        // Вектор отражения света от поверхности (формула 3.4 из методички, адаптированная)
                        Vec3 R = (fragNorm * (2.0f * dot(fragNorm, L))) - L;

                        float spec = std::pow(std::max(0.0f, dot(R, V)), shininess);

                        // --- ИДЕАЛЬНЫЙ ФИКС ПЕРЕХОДА В ТЕНЬ ---
                        // Создаем множитель, который равен 1.0 (полный блик) на свету,
                        // но стремительно и ПЛАВНО падает до 0.0 у самой границы тени (когда diff приближается к нулю).
                        float fade = std::min(diff * 4.0f, 1.0f);
                        spec = spec * fade; // Умножаем блик на это затухание

                        Vec3 specular = { 190.0f, 190.0f, 255.0f }; // Блик всегда цвета лампочки (белый)
                        specular = specular * (spec * specularStrength);

                        // ИТОГ: Складываем все три компоненты света (Формула 3.5)
                        Vec3 finalColorVec = ambient + diffuse + specular;

                        // Защита от пересвета (цвет не может быть больше 255)
                        int r = std::min(255, (int)finalColorVec.x);
                        int g = std::min(255, (int)finalColorVec.y);
                        int b = std::min(255, (int)finalColorVec.z);

                        pixelBuffer[index] = (r << 16) | (g << 8) | b;
                    }
                }
            }
        }
    }
}


int ClipTriangleAgainstNearPlane(Vertex in_tri[3], Vertex out_tri1[3], Vertex out_tri2[3]) {
    const float Z_NEAR = 0.1f;

    const Vertex* inside[3];  int insideCount = 0;
    const Vertex* outside[3]; int outsideCount = 0;

    for (int i = 0; i < 3; i++) {
        if (in_tri[i].posClip.w >= Z_NEAR) {
            inside[insideCount++] = &in_tri[i];
        }
        else {
            outside[outsideCount++] = &in_tri[i];
        }
    }

    auto IntersectPlane = [&](const Vertex& pInside, const Vertex& pOutside) {
        float t = (Z_NEAR - pInside.posClip.w) / (pOutside.posClip.w - pInside.posClip.w);
        return LerpVertex(pInside, pOutside, t); 
        };

    if (insideCount == 0) return 0;

    if (insideCount == 3) {
        out_tri1[0] = *inside[0]; out_tri1[1] = *inside[1]; out_tri1[2] = *inside[2];
        return 1;
    }

    if (insideCount == 1 && outsideCount == 2) {
        out_tri1[0] = *inside[0];
        out_tri1[1] = IntersectPlane(*inside[0], *outside[0]);
        out_tri1[2] = IntersectPlane(*inside[0], *outside[1]);
        return 1;
    }

    if (insideCount == 2 && outsideCount == 1) {
        out_tri1[0] = *inside[0];
        out_tri1[1] = *inside[1];
        out_tri1[2] = IntersectPlane(*inside[0], *outside[0]);

        out_tri2[0] = *inside[1];
        out_tri2[1] = out_tri1[2];
        out_tri2[2] = IntersectPlane(*inside[1], *outside[0]);
        return 2;
    }
    return 0;
}


LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
    switch (uMsg) {
    case WM_KEYDOWN:
        if (wParam == 'O') {
            std::string path = OpenFileDialog(hwnd);
            if (!path.empty()) LoadObj(path);
        }
        if (wParam == 'E') {
            cameraTarget = {0, 0, 0};
        }
        if (wParam == 'L') {
            lightDirMobility = !lightDirMobility;
        }
        if (wParam == VK_ESCAPE) {
            PostQuitMessage(0);
        }
        if (wParam == '1') { currentLab = 1; }
        if (wParam == '2') { currentLab = 2; }
        if (wParam == '3') { currentLab = 3; }
        if (wParam == '4') { currentLab = 4; }
        return 0;


    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
        lastMousePos.x = LOWORD(lParam);
        lastMousePos.y = HIWORD(lParam);
        SetCapture(hwnd);
        return 0;

    case WM_LBUTTONUP:
    case WM_RBUTTONUP:

        if (!(wParam & MK_LBUTTON) && !(wParam & MK_RBUTTON)) {
            ReleaseCapture();
        }
        return 0;

    case WM_MOUSEMOVE:
    {
        int x = LOWORD(lParam);
        int y = HIWORD(lParam);
        int dx = x - lastMousePos.x;
        int dy = y - lastMousePos.y;

        bool lmb = wParam & MK_LBUTTON;
        bool rmb = wParam & MK_RBUTTON;

        if (lmb && rmb) {


            float speed = cameraDist * 0.002f;

            Vec3 forward = { std::sin(cameraYaw) * std::cos(cameraPitch), std::sin(cameraPitch), std::cos(cameraYaw) * std::cos(cameraPitch) };
            Vec3 upWorld = { 0, 1, 0 };
            Vec3 right = cross(upWorld, forward).normalize();
            Vec3 upCam = cross(forward, right).normalize();


            cameraTarget = cameraTarget + (right * (-dx * speed));
            cameraTarget = cameraTarget + (upCam * (dy * speed));

        }
        else if (lmb) {

            cameraYaw -= dx * 0.005f;
            cameraPitch -= dy * 0.005f;
            if (cameraPitch > 1.5f) cameraPitch = 1.5f;
            if (cameraPitch < -1.5f) cameraPitch = -1.5f;
        }

        lastMousePos.x = x;
        lastMousePos.y = y;
    }
    return 0;

    case WM_MOUSEWHEEL:
    {
        short delta = GET_WHEEL_DELTA_WPARAM(wParam);
        cameraDist -= delta * 0.005f * (cameraDist * 0.1f);
        if (cameraDist < 0.1f) cameraDist = 0.1f;
    }
    return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, uMsg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow) {

    screenWidth = GetSystemMetrics(SM_CXSCREEN);
    screenHeight = GetSystemMetrics(SM_CYSCREEN);

    const wchar_t CLASS_NAME[] = L"Raw3DClass";
    WNDCLASSW wc = { 0 };
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = CLASS_NAME;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassW(&wc);


    HWND hwnd = CreateWindowExW(
        0, CLASS_NAME, L"Raw3D Fullscreen",
        WS_POPUP | WS_VISIBLE,
        0, 0, screenWidth, screenHeight,
        NULL, NULL, hInstance, NULL
    );

    if (!hwnd) return 0;

    ShowWindow(hwnd, SW_SHOW);


    pixelBuffer = new uint32_t[screenWidth * screenHeight];
    zBuffer = new float[screenWidth * screenHeight];
    HDC hdc = GetDC(hwnd);

    BITMAPINFO bmi = { 0 };
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = screenWidth;
    bmi.bmiHeader.biHeight = -screenHeight;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;


    modelVertices = {{-1,-1,1}, {1,-1,1}, {1,-1,-1},{-1,-1,-1},{0,1,0}};
    modelFaces = {{0,1,4},{1,2,4},{2,3,4},{3,0,4},{0,3,2},{0,2,1}};
    NormalizeModel();
    CalculateNormals();

    MSG msg = { };
    while (true) {
        if (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) break;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        else {

            std::fill(pixelBuffer, pixelBuffer + screenWidth * screenHeight, 0x000000);
            std::fill(zBuffer, zBuffer + screenWidth * screenHeight, std::numeric_limits<float>::infinity());

            Vec3 camOffset;
            camOffset.x = cameraDist * std::sin(cameraYaw) * std::cos(cameraPitch);
            camOffset.y = cameraDist * std::sin(cameraPitch);
            camOffset.z = cameraDist * std::cos(cameraYaw) * std::cos(cameraPitch);

            Vec3 camPos = cameraTarget + camOffset;

            Matrix4 view = LookAt(camPos, cameraTarget, { 0,1,0 });
            Matrix4 proj = Perspective(PI / 3.0f, (float)screenWidth / screenHeight, 0.1f, 1000.0f);
            Matrix4 vp = MultiplyMM(proj, view);

            if (!modelFaces.empty()) {
                for (const auto& face : modelFaces) {

                    // 1. Берем 3D-координаты вершин
                    Vec3 v0 = modelVertices[face.v[0]];
                    Vec3 v1 = modelVertices[face.v[1]];
                    Vec3 v2 = modelVertices[face.v[2]];

                    // 2. Берем ГЛАДКИЕ нормали для этих вершин (которые мы считали в Шаге 1)
                    Vec3 n0 = modelNormals[face.v[0]];
                    Vec3 n1 = modelNormals[face.v[1]];
                    Vec3 n2 = modelNormals[face.v[2]];

                    // 3. Считаем плоскую нормаль всего треугольника (нужна только для отсечения задних граней)
                    Vec3 flatNormal = cross(v1 - v0, v2 - v0).normalize();

                    // Отсечение задних граней (Backface Culling)
                    if (currentLab >= 2) {
                        Vec3 viewDir = (camPos - v0).normalize();
                        if (dot(flatNormal, viewDir) < 0.0f) {
                            continue; // Выбрасываем треугольник
                        }
                    }

                    // Обновляем направление света, чтобы он светил из камеры (твоя фишка)
                    if (lightDirMobility) lightDir = (camPos - cameraTarget).normalize();

                    // --- ЛАБА 2: Считаем ОДИН цвет на весь треугольник (Flat Shading) ---
                    uint32_t triangleColor = 0;
                    if (currentLab == 2) {
                        float intensity = std::max(0.0f, dot(flatNormal, lightDir));
                        intensity = 0.2f + 0.8f * intensity;
                        uint8_t colorValue = (uint8_t)(255.0f * intensity);
                        triangleColor = (colorValue << 16) | (colorValue << 8) | colorValue;
                    }

                    // =========================================================
                    // 4. УПАКОВКА В ВЕРШИНЫ (Готовим данные для отсечения и Фонга)
                    // =========================================================
                    Vertex verts[3];
                    // Умножаем на матрицы, чтобы получить координаты для экрана (posClip)
                    // И сохраняем реальные 3D-координаты (posWorld) и нормаль (normal)
                    verts[0] = { MultiplyMV(vp, {v0.x, v0.y, v0.z, 1.0f}), v0, n0 };
                    verts[1] = { MultiplyMV(vp, {v1.x, v1.y, v1.z, 1.0f}), v1, n1 };
                    verts[2] = { MultiplyMV(vp, {v2.x, v2.y, v2.z, 1.0f}), v2, n2 };

                    // 5. Отсекаем об края экрана! (Теперь режутся структуры Vertex)
                    Vertex clippedTriangles[2][3];
                    int numTriangles = ClipTriangleAgainstNearPlane(verts, clippedTriangles[0], clippedTriangles[1]);

                    // 6. Цикл отрисовки получившихся (отрезанных) треугольников
                    for (int t = 0; t < numTriangles; t++) {

                        // Перевод в пиксели экрана (Perspective Divide)
                        for (int i = 0; i < 3; ++i) {
                            float invW = 1.0f / clippedTriangles[t][i].posClip.w;
                            clippedTriangles[t][i].posClip.x = (clippedTriangles[t][i].posClip.x * invW + 1.0f) * 0.5f * screenWidth;
                            clippedTriangles[t][i].posClip.y = (1.0f - clippedTriangles[t][i].posClip.y * invW) * 0.5f * screenHeight;
                            clippedTriangles[t][i].posClip.z = clippedTriangles[t][i].posClip.z * invW; // Сохраняем Z
                        }


                        if (currentLab == 1) {
                            DrawLine((int)clippedTriangles[t][0].posClip.x, (int)clippedTriangles[t][0].posClip.y,
                                (int)clippedTriangles[t][1].posClip.x, (int)clippedTriangles[t][1].posClip.y, 0x00FFFF);
                            DrawLine((int)clippedTriangles[t][1].posClip.x, (int)clippedTriangles[t][1].posClip.y,
                                (int)clippedTriangles[t][2].posClip.x, (int)clippedTriangles[t][2].posClip.y, 0x00FFFF);
                            DrawLine((int)clippedTriangles[t][2].posClip.x, (int)clippedTriangles[t][2].posClip.y,
                                (int)clippedTriangles[t][0].posClip.x, (int)clippedTriangles[t][0].posClip.y, 0x00FFFF);
                        }
                        else if (currentLab >= 2) {
                            DrawTriangle(clippedTriangles[t][0], clippedTriangles[t][1], clippedTriangles[t][2], triangleColor, camPos);
                        }
                    }
                }
            }

            StretchDIBits(hdc, 0, 0, screenWidth, screenHeight, 0, 0, screenWidth, screenHeight, pixelBuffer, &bmi, DIB_RGB_COLORS, SRCCOPY);
        }
    }
    delete[] zBuffer;
    delete[] pixelBuffer;
    return 0;
}