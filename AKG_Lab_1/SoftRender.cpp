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
float cameraYaw = 0.0f;
float cameraPitch = 0.0f;
float cameraDist = 5.0f;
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


int ClipTriangleAgainstNearPlane(Vec4 in_tri[3], Vec4 out_tri1[3], Vec4 out_tri2[3]) {
    const float Z_NEAR = 0.1f; 

    const Vec4* inside[3];  int insideCount = 0;
    const Vec4* outside[3]; int outsideCount = 0;

    // Сортируем вершины: какие перед экраном, какие за головой камеры
    for (int i = 0; i < 3; i++) {
        if (in_tri[i].w >= Z_NEAR) {
            inside[insideCount++] = &in_tri[i];
        }
        else {
            outside[outsideCount++] = &in_tri[i];
        }
    }

    // Лямбда-функция для поиска точки пробития экрана
    auto IntersectPlane = [&](const Vec4& pInside, const Vec4& pOutside) {
        float t = (Z_NEAR - pInside.w) / (pOutside.w - pInside.w);
        return Lerp(pInside, pOutside, t);
        };

    if (insideCount == 0) return 0; // Весь треугольник сзади

    if (insideCount == 3) {         // Весь треугольник спереди
        out_tri1[0] = *inside[0]; out_tri1[1] = *inside[1]; out_tri1[2] = *inside[2];
        return 1;
    }

    if (insideCount == 1 && outsideCount == 2) { // Остался один маленький треугольник
        out_tri1[0] = *inside[0];
        out_tri1[1] = IntersectPlane(*inside[0], *outside[0]);
        out_tri1[2] = IntersectPlane(*inside[0], *outside[1]);
        return 1;
    }

    if (insideCount == 2 && outsideCount == 1) { // Получился четырехугольник (режем на 2 треугольника)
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
        if (wParam == VK_ESCAPE) {
            PostQuitMessage(0);
        }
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
    HDC hdc = GetDC(hwnd);

    BITMAPINFO bmi = { 0 };
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = screenWidth;
    bmi.bmiHeader.biHeight = -screenHeight;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;


    modelVertices = { {-1,-1,-1}, {1,-1,-1}, {1,-1,1}, {-1,-1,1}, {0,1,0} };
    modelFaces = { {0,1,4}, {1,2,4}, {2,3,4}, {3,0,4}, {0,3,2}, {0,2,1} };
    NormalizeModel();

    MSG msg = { };
    while (true) {
        if (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
            if (msg.message == WM_QUIT) break;
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        else {

            std::fill(pixelBuffer, pixelBuffer + screenWidth * screenHeight, 0x000000);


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

                    // 1. Умножаем вершины на матрицы (переводим в Clip Space)
                    Vec4 clipSpaceVerts[3];
                    for (int i = 0; i < 3; ++i) {
                        Vec4 v = { modelVertices[face.v[i]].x, modelVertices[face.v[i]].y, modelVertices[face.v[i]].z, 1.0f };
                        clipSpaceVerts[i] = MultiplyMV(vp, v);
                    }

                    // 2. Отсекаем треугольник об экран! 
                    Vec4 clippedTriangles[2][3];
                    int numTriangles = ClipTriangleAgainstNearPlane(clipSpaceVerts, clippedTriangles[0], clippedTriangles[1]);

                    // 3. Рисуем только то, что осталось после обрезки
                    for (int t = 0; t < numTriangles; t++) {
                        Vec3 p[3];
                        for (int i = 0; i < 3; ++i) {
                            // Perspective Divide (создает эффект перспективы)
                            float invW = 1.0f / clippedTriangles[t][i].w;
                            p[i].x = (clippedTriangles[t][i].x * invW + 1.0f) * 0.5f * screenWidth;
                            p[i].y = (1.0f - clippedTriangles[t][i].y * invW) * 0.5f * screenHeight;
                        }

                        // Рисуем линии нового обрезанного треугольника
                        DrawLine((int)p[0].x, (int)p[0].y, (int)p[1].x, (int)p[1].y, 0x00FFFF);
                        DrawLine((int)p[1].x, (int)p[1].y, (int)p[2].x, (int)p[2].y, 0x00FFFF);
                        DrawLine((int)p[2].x, (int)p[2].y, (int)p[0].x, (int)p[0].y, 0x00FFFF);
                    }
                }
            }

            StretchDIBits(hdc, 0, 0, screenWidth, screenHeight, 0, 0, screenWidth, screenHeight, pixelBuffer, &bmi, DIB_RGB_COLORS, SRCCOPY);
        }
    }

    delete[] pixelBuffer;
    return 0;
}