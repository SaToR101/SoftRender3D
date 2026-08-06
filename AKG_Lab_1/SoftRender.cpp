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


struct Vec2 { float u, v; };

Vec2 operator+(const Vec2& a, const Vec2& b) { return { a.u + b.u, a.v + b.v }; }
Vec2 operator-(const Vec2& a, const Vec2& b) { return { a.u - b.u, a.v - b.v }; }
Vec2 operator*(const Vec2& a, float s) { return { a.u * s, a.v * s }; }

Vec2 Lerp(const Vec2& a, const Vec2& b, float t) {
    return a + (b - a) * t;
}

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
    Vec4 posClip;
    Vec3 posWorld;
    Vec3 normal;
    Vec2 uv;
    Vec3 tangent;
    Vec3 bitangent;
};

Vertex LerpVertex(const Vertex& a, const Vertex& b, float t) {
    Vertex res;
    res.posClip = Lerp(a.posClip, b.posClip, t);
    res.posWorld = a.posWorld + (b.posWorld - a.posWorld) * t;
    res.normal = (a.normal + (b.normal - a.normal) * t).normalize();
    res.uv = Lerp(a.uv, b.uv, t);
    res.tangent = (a.tangent + (b.tangent - a.tangent) * t).normalize();
    res.bitangent = (a.bitangent + (b.bitangent - a.bitangent) * t).normalize();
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

struct Face {
    int v[3];
    int uv[3];
};
std::vector<Vec3> modelVertices;
std::vector<Vec2> rawUVs;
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
    modelNormals.assign(modelVertices.size(), { 0, 0, 0 });

    for (const auto& face : modelFaces) {
        Vec3 v0 = modelVertices[face.v[0]];
        Vec3 v1 = modelVertices[face.v[1]];
        Vec3 v2 = modelVertices[face.v[2]];


        Vec3 normal = cross(v1 - v0, v2 - v0).normalize();

        modelNormals[face.v[0]] += normal;
        modelNormals[face.v[1]] += normal;
        modelNormals[face.v[2]] += normal;
    }

    for (auto& n : modelNormals) {
        n = n.normalize();
    }
}

bool LoadObj(const std::string& filename) {
    modelVertices.clear();
    rawUVs.clear();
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
        else if (line.substr(0, 3) == "vt ") {
            std::stringstream ss(line.substr(3));
            Vec2 uv; ss >> uv.u >> uv.v;
            rawUVs.push_back(uv);
        }
        else if (line.substr(0, 2) == "f ") {
            std::stringstream ss(line.substr(2));
            std::string s;
            std::vector<std::string> tokens;

            while (ss >> s) {
                tokens.push_back(s);
            }

            auto ParseToken = [](const std::string& token, int& vIdx, int& uvIdx) {
                size_t firstSlash = token.find('/');
                size_t secondSlash = token.find('/', firstSlash + 1);
                vIdx = std::stoi(token.substr(0, firstSlash)) - 1;

                if (firstSlash != std::string::npos && secondSlash != std::string::npos && secondSlash > firstSlash + 1) {
                    uvIdx = std::stoi(token.substr(firstSlash + 1, secondSlash - firstSlash - 1)) - 1;
                }
                else {
                    uvIdx = 0;
                }
                };

            if (tokens.size() == 3) {
                Face f;
                ParseToken(tokens[0], f.v[0], f.uv[0]);
                ParseToken(tokens[1], f.v[1], f.uv[1]);
                ParseToken(tokens[2], f.v[2], f.uv[2]);
                modelFaces.push_back(f);
            }
            else if (tokens.size() == 4) {
                Face f1, f2;
                ParseToken(tokens[0], f1.v[0], f1.uv[0]);
                ParseToken(tokens[1], f1.v[1], f1.uv[1]);
                ParseToken(tokens[2], f1.v[2], f1.uv[2]);
                modelFaces.push_back(f1);


                ParseToken(tokens[0], f2.v[0], f2.uv[0]);
                ParseToken(tokens[2], f2.v[1], f2.uv[1]);
                ParseToken(tokens[3], f2.v[2], f2.uv[2]);
                modelFaces.push_back(f2);
            }
        }
    }
    NormalizeModel();
    CalculateNormals();
    return true;
}


struct Texture {
    int width = 0, height = 0;
    std::vector<uint32_t> data;

    Vec3 Sample(float u, float v) const {
        if (data.empty()) return { 255, 255, 255 };

        u = u - std::floor(u);
        v = v - std::floor(v);

        int tx = (int)(u * (width - 1));
        int ty = (int)(v * (height - 1));

        uint32_t color = data[ty * width + tx];

        float r = ((color >> 16) & 0xFF);
        float g = ((color >> 8) & 0xFF);
        float b = (color & 0xFF);
        return { r, g, b };
    }
};

bool LoadBMP(const std::string& filename, Texture& tex) {
    std::ifstream f(filename, std::ios::binary);
    if (!f.is_open()) return false;

    uint8_t header[54];
    f.read((char*)header, 54);
    if (header[0] != 'B' || header[1] != 'M') return false;

    tex.width = *(int*)&header[18];
    tex.height = *(int*)&header[22];
    int bpp = *(short*)&header[28];

    int dataOffset = *(int*)&header[10];
    f.seekg(dataOffset, std::ios::beg);

    int bytesPerPixel = bpp / 8;
    int rowPadding = (4 - (tex.width * bytesPerPixel) % 4) % 4;

    tex.data.resize(tex.width * tex.height);

    std::vector<uint8_t> rowData(tex.width * bytesPerPixel + rowPadding);

    for (int y = 0; y < tex.height; y++) {
        f.read((char*)rowData.data(), rowData.size());
        for (int x = 0; x < tex.width; x++) {
            int idx = x * bytesPerPixel;
            uint8_t b = rowData[idx];
            uint8_t g = rowData[idx + 1];
            uint8_t r = rowData[idx + 2];

            tex.data[y * tex.width + x] = (r << 16) | (g << 8) | b;
        }
    }
    return true;
}

Texture diffuseMap;
Texture specularMap;
Texture normalMap;
Texture normalMapTangent;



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
Vec3 localLightDir;
Vec3 cameraTarget = { 0, 0, 0 };
POINT lastMousePos;

struct PointLight {
    Vec3 pos;
    Vec3 color;
};

std::vector<PointLight> placedLights;
bool isFlashlightOn = true;
bool showUI = false;


int uiFocus = 0;
std::string strObjColor = "200 200 200";
std::string strLightColor = "255 255 255";

Vec3 currentObjColor = { 200, 200, 200 };
Vec3 currentLightColor = { 255, 255, 255 };

Vec3 ParseColor(const std::string& str) {
    std::stringstream ss(str);
    int r = 255, g = 255, b = 255;
    ss >> r >> g >> b;
    return { (float)std::clamp(r, 0, 255), (float)std::clamp(g, 0, 255), (float)std::clamp(b, 0, 255) };
}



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

                    if (currentLab == 2) {
                        pixelBuffer[index] = flatColor;
                    }
                    else if (currentLab >= 3) {
                        Vec3 fragPos = v0.posWorld * w0 + v1.posWorld * w1 + v2.posWorld * w2;
                        Vec3 fragNorm = (v0.normal * w0 + v1.normal * w1 + v2.normal * w2).normalize();
                        Vec3 V = (camPos - fragPos).normalize();

                        Vec3 texColor = currentObjColor;
                        Vec2 fragUV = { 0, 0 };


                        if (currentLab >= 4) {
                            float invW0 = 1.0f / v0.posClip.w; float invW1 = 1.0f / v1.posClip.w; float invW2 = 1.0f / v2.posClip.w;
                            float invW_interp = w0 * invW0 + w1 * invW1 + w2 * invW2;
                            fragUV.u = (v0.uv.u * invW0 * w0 + v1.uv.u * invW1 * w1 + v2.uv.u * invW2 * w2) / invW_interp;
                            fragUV.v = (v0.uv.v * invW0 * w0 + v1.uv.v * invW1 * w1 + v2.uv.v * invW2 * w2) / invW_interp;

                            if (!diffuseMap.data.empty()) {
                                texColor = diffuseMap.Sample(fragUV.u, fragUV.v);
                            }
                        }
                        else {
                            fragUV = v0.uv * w0 + v1.uv * w1 + v2.uv * w2;
                        }

                        Vec3 baseColorLin = {
                            std::pow(texColor.x / 255.0f, 2.2f),
                            std::pow(texColor.y / 255.0f, 2.2f),
                            std::pow(texColor.z / 255.0f, 2.2f)
                        };

                        if (currentLab >= 4) {
                            if (!normalMapTangent.data.empty()) {
                                Vec3 T = (v0.tangent * w0 + v1.tangent * w1 + v2.tangent * w2).normalize();
                                Vec3 B = (v0.bitangent * w0 + v1.bitangent * w1 + v2.bitangent * w2).normalize();
                                Vec3 N = fragNorm;
                                T = (T - N * dot(T, N)).normalize();

                                Vec3 normPixel = normalMapTangent.Sample(fragUV.u, fragUV.v);
                                Vec3 localNorm = { (normPixel.x / 255.0f) * 2.0f - 1.0f, (normPixel.y / 255.0f) * 2.0f - 1.0f, (normPixel.z / 255.0f) * 2.0f - 1.0f };

                                fragNorm.x = T.x * localNorm.x + B.x * localNorm.y + N.x * localNorm.z;
                                fragNorm.y = T.y * localNorm.x + B.y * localNorm.y + N.y * localNorm.z;
                                fragNorm.z = T.z * localNorm.x + B.z * localNorm.y + N.z * localNorm.z;
                                fragNorm = fragNorm.normalize();
                            }
                            else if (!normalMap.data.empty()) {
                                Vec3 normPixel = normalMap.Sample(fragUV.u, fragUV.v);
                                fragNorm.x = (normPixel.x / 255.0f) * 2.0f - 1.0f;
                                fragNorm.y = (normPixel.y / 255.0f) * 2.0f - 1.0f;
                                fragNorm.z = (normPixel.z / 255.0f) * 2.0f - 1.0f;
                                fragNorm = fragNorm.normalize();
                            }
                        }

                        Vec3 hdrColor = baseColorLin * 0.02f;

                        auto CalcLight = [&](Vec3 lPos, Vec3 lColor, bool isFlashlight) {
                            Vec3 lightVec = lPos - fragPos;
                            float distSq = dot(lightVec, lightVec);
                            float distance = std::sqrt(distSq);

                            if (distance < 0.001f) distance = 0.001f;
                            Vec3 L = lightVec * (1.0f / distance);

                            float attenuation = isFlashlight ? 1.0f : 1.0f / (1.0f + 0.5f * distSq);

                            float lightIntensity = isFlashlight ? 1.5f : 10.0f;

                            Vec3 lightColorLin = {
                                std::pow(lColor.x / 255.0f, 2.2f) * lightIntensity * attenuation,
                                std::pow(lColor.y / 255.0f, 2.2f) * lightIntensity * attenuation,
                                std::pow(lColor.z / 255.0f, 2.2f) * lightIntensity * attenuation
                            };

                            float diff = std::max(0.0f, dot(fragNorm, L));
                            Vec3 diffuse = baseColorLin * diff;

                            float spec = 0.0f;
                            float currentSpecularStrength = 0.8f;
                            if (currentLab >= 4 && !specularMap.data.empty()) {
                                currentSpecularStrength = specularMap.Sample(fragUV.u, fragUV.v).x / 255.0f;
                            }

                            if (diff > 0.0f) {
                                Vec3 H = (L + V).normalize();
                                spec = std::pow(std::max(0.0f, dot(fragNorm, H)), 256) * std::min(diff * 4.0f, 1.0f);
                            }
                            Vec3 specular = { spec * currentSpecularStrength, spec * currentSpecularStrength, spec * currentSpecularStrength };

                            return Vec3{ (diffuse.x + specular.x) * lightColorLin.x,
                                         (diffuse.y + specular.y) * lightColorLin.y,
                                         (diffuse.z + specular.z) * lightColorLin.z };
                            };


                        if (isFlashlightOn) hdrColor += CalcLight(camPos, currentLightColor, true);
                        for (const auto& light : placedLights) hdrColor += CalcLight(light.pos, light.color, false);


                        float exposure = 1.2f;
                        hdrColor = hdrColor * exposure;


                        auto ACESFilm = [](Vec3 x) {
                            float a = 2.51f, b = 0.03f, c = 2.43f, d = 0.59f, e = 0.14f;
                            Vec3 res;
                            res.x = std::clamp((x.x * (a * x.x + b)) / (x.x * (c * x.x + d) + e), 0.0f, 1.0f);
                            res.y = std::clamp((x.y * (a * x.y + b)) / (x.y * (c * x.y + d) + e), 0.0f, 1.0f);
                            res.z = std::clamp((x.z * (a * x.z + b)) / (x.z * (c * x.z + d) + e), 0.0f, 1.0f);
                            return res;
                            };
                        Vec3 ldrColor = ACESFilm(hdrColor);

                        float gamma = 1.0f / 2.2f;
                        ldrColor.x = std::pow(ldrColor.x, gamma);
                        ldrColor.y = std::pow(ldrColor.y, gamma);
                        ldrColor.z = std::pow(ldrColor.z, gamma);

                        int r = std::clamp((int)(ldrColor.x * 255.0f), 0, 255);
                        int g = std::clamp((int)(ldrColor.y * 255.0f), 0, 255);
                        int b = std::clamp((int)(ldrColor.z * 255.0f), 0, 255);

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

        if (wParam == VK_ESCAPE) PostQuitMessage(0);
        if (wParam == 'C') showUI = !showUI;
        if (wParam == VK_TAB && showUI) uiFocus = (uiFocus + 1) % 3;

        if (wParam == 'O') {
            std::string path = OpenFileDialog(hwnd);
            if (!path.empty()) LoadObj(path);
        }
        if (wParam == 'T') {
            OPENFILENAMEA ofn = { 0 };
            char szFile[260] = { 0 };
            ofn.lStructSize = sizeof(ofn);
            ofn.hwndOwner = hwnd;
            ofn.lpstrFile = szFile;
            ofn.nMaxFile = sizeof(szFile);
            ofn.lpstrFilter = "BMP Texture\0*.bmp\0All Files\0*.*\0";
            if (GetOpenFileNameA(&ofn) == TRUE) LoadBMP(ofn.lpstrFile, diffuseMap);
        }
        if (wParam == 'Y') {
            OPENFILENAMEA ofn = { 0 }; char szFile[260] = { 0 };
            ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = hwnd;
            ofn.lpstrFile = szFile; ofn.nMaxFile = sizeof(szFile);
            ofn.lpstrFilter = "BMP Texture\0*.bmp\0All Files\0*.*\0";
            if (GetOpenFileNameA(&ofn) == TRUE) LoadBMP(ofn.lpstrFile, specularMap);
        }

        if (wParam == 'N') {
            OPENFILENAMEA ofn = { 0 }; char szFile[260] = { 0 };
            ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = hwnd;
            ofn.lpstrFile = szFile; ofn.nMaxFile = sizeof(szFile);
            ofn.lpstrFilter = "BMP Texture\0*.bmp\0All Files\0*.*\0";
            if (GetOpenFileNameA(&ofn) == TRUE) LoadBMP(ofn.lpstrFile, normalMap);
        }
        if (wParam == 'U') {
            OPENFILENAMEA ofn = { 0 }; char szFile[260] = { 0 };
            ofn.lStructSize = sizeof(ofn); ofn.hwndOwner = hwnd;
            ofn.lpstrFile = szFile; ofn.nMaxFile = sizeof(szFile);
            ofn.lpstrFilter = "BMP Texture\0*.bmp\0All Files\0*.*\0";
            if (GetOpenFileNameA(&ofn) == TRUE) LoadBMP(ofn.lpstrFile, normalMapTangent);
        }

        if (wParam == 'E') cameraTarget = { 0, 0, 0 };
        if (wParam == 'L') lightDirMobility = !lightDirMobility;

        if (currentLab >= 3) {
            if (wParam == 'F') isFlashlightOn = !isFlashlightOn;
            if (wParam == 'Z' && (GetAsyncKeyState(VK_CONTROL) & 0x8000)) {
                if (!placedLights.empty()) placedLights.pop_back();
            }
        }


        if (showUI && uiFocus != 0) {
            std::string* activeStr = (uiFocus == 1) ? &strObjColor : &strLightColor;

            if (wParam == VK_BACK && !activeStr->empty()) {
                activeStr->pop_back();
            }
            else if (wParam == VK_SPACE) {
                if (activeStr->length() < 15) *activeStr += ' ';
            }
            else if (wParam >= '0' && wParam <= '9') {
                if (activeStr->length() < 15) *activeStr += (char)wParam;
            }
            else if (wParam >= VK_NUMPAD0 && wParam <= VK_NUMPAD9) {
                if (activeStr->length() < 15) *activeStr += (char)('0' + (wParam - VK_NUMPAD0));
            }


            if (uiFocus == 1) currentObjColor = ParseColor(strObjColor);
            if (uiFocus == 2) currentLightColor = ParseColor(strLightColor);
        }

        else {
            if (wParam == '1') currentLab = 1;
            if (wParam == '2') currentLab = 2;
            if (wParam == '3') currentLab = 3;
            if (wParam == '4') currentLab = 4;


            if (wParam == VK_SPACE && isFlashlightOn && currentLab >= 3) {
                Vec3 camPos = cameraTarget + Vec3{ cameraDist * std::sin(cameraYaw) * std::cos(cameraPitch),
                                                   cameraDist * std::sin(cameraPitch),
                                                   cameraDist * std::cos(cameraYaw) * std::cos(cameraPitch) };
                placedLights.push_back({ camPos, currentLightColor });
            }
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
    zBuffer = new float[screenWidth * screenHeight];

    HDC hdc = GetDC(hwnd);
    HDC memDC = CreateCompatibleDC(hdc);
    HBITMAP memBitmap = CreateCompatibleBitmap(hdc, screenWidth, screenHeight);
    SelectObject(memDC, memBitmap);

    BITMAPINFO bmi = { 0 };
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = screenWidth;
    bmi.bmiHeader.biHeight = -screenHeight;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;


    modelVertices = { {-1,-1,1}, {1,-1,1}, {1,-1,-1},{-1,-1,-1},{0,1,0} };
    modelFaces = { {0,1,4},{1,2,4},{2,3,4},{3,0,4},{0,3,2},{0,2,1} };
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
                if (lightDirMobility) { lightDir = camPos; }
                for (const auto& face : modelFaces) {

                    Vec3 v0 = modelVertices[face.v[0]];
                    Vec3 v1 = modelVertices[face.v[1]];
                    Vec3 v2 = modelVertices[face.v[2]];

                    Vec3 n0 = modelNormals[face.v[0]];
                    Vec3 n1 = modelNormals[face.v[1]];
                    Vec3 n2 = modelNormals[face.v[2]];

                    Vec3 flatNormal = cross(v1 - v0, v2 - v0).normalize();

                    if (currentLab >= 2) {
                        Vec3 viewDir = (camPos - v0).normalize();
                        if (dot(flatNormal, viewDir) < 0.0f) {
                            continue;
                        }
                    }

                    uint32_t triangleColor = 0;


                    if (currentLab == 2) {
                        Vec3 triangleCenter = (v0 + v1 + v2) * (1.0f / 3.0f);

                        localLightDir = (lightDir - triangleCenter).normalize();

                        float intensity = std::max(0.0f, dot(flatNormal, localLightDir));

                        intensity = 0.2f + 0.8f * intensity;

                        uint8_t colorValue = (uint8_t)(255.0f * intensity);
                        triangleColor = (colorValue << 16) | (colorValue << 8) | colorValue;
                    }



                    Vec2 uv0 = rawUVs.empty() ? Vec2{ 0,0 } : rawUVs[face.uv[0]];
                    Vec2 uv1 = rawUVs.empty() ? Vec2{ 0,0 } : rawUVs[face.uv[1]];
                    Vec2 uv2 = rawUVs.empty() ? Vec2{ 0,0 } : rawUVs[face.uv[2]];

                    Vec3 edge1 = v1 - v0;
                    Vec3 edge2 = v2 - v0;
                    Vec2 deltaUV1 = uv1 - uv0;
                    Vec2 deltaUV2 = uv2 - uv0;

                    float f = 1.0f / (deltaUV1.u * deltaUV2.v - deltaUV2.u * deltaUV1.v);

                    Vec3 tangent = { 0,0,0 };
                    Vec3 bitangent = { 0,0,0 };

                    if (!rawUVs.empty()) {
                        tangent.x = f * (deltaUV2.v * edge1.x - deltaUV1.v * edge2.x);
                        tangent.y = f * (deltaUV2.v * edge1.y - deltaUV1.v * edge2.y);
                        tangent.z = f * (deltaUV2.v * edge1.z - deltaUV1.v * edge2.z);
                        tangent = tangent.normalize();

                        bitangent.x = f * (-deltaUV2.u * edge1.x + deltaUV1.u * edge2.x);
                        bitangent.y = f * (-deltaUV2.u * edge1.y + deltaUV1.u * edge2.y);
                        bitangent.z = f * (-deltaUV2.u * edge1.z + deltaUV1.u * edge2.z);
                        bitangent = bitangent.normalize();
                    }

                    Vertex verts[3];
                    verts[0] = { MultiplyMV(vp, {v0.x, v0.y, v0.z, 1.0f}), v0, n0, uv0, tangent, bitangent };
                    verts[1] = { MultiplyMV(vp, {v1.x, v1.y, v1.z, 1.0f}), v1, n1, uv1, tangent, bitangent };
                    verts[2] = { MultiplyMV(vp, {v2.x, v2.y, v2.z, 1.0f}), v2, n2, uv2, tangent, bitangent };

                    Vertex clippedTriangles[2][3];
                    int numTriangles = ClipTriangleAgainstNearPlane(verts, clippedTriangles[0], clippedTriangles[1]);


                    for (int t = 0; t < numTriangles; t++) {


                        for (int i = 0; i < 3; ++i) {
                            float invW = 1.0f / clippedTriangles[t][i].posClip.w;
                            clippedTriangles[t][i].posClip.x = (clippedTriangles[t][i].posClip.x * invW + 1.0f) * 0.5f * screenWidth;
                            clippedTriangles[t][i].posClip.y = (1.0f - clippedTriangles[t][i].posClip.y * invW) * 0.5f * screenHeight;
                            clippedTriangles[t][i].posClip.z = clippedTriangles[t][i].posClip.z * invW;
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

            StretchDIBits(memDC, 0, 0, screenWidth, screenHeight, 0, 0, screenWidth, screenHeight, pixelBuffer, &bmi, DIB_RGB_COLORS, SRCCOPY);


            if (currentLab >= 2) {
                for (const auto& light : placedLights) {
                    Vec4 lp = MultiplyMV(vp, { light.pos.x, light.pos.y, light.pos.z, 1.0f });
                    if (lp.w > 0.1f) {
                        float invW = 1.0f / lp.w;
                        int lx = (lp.x * invW + 1.0f) * 0.5f * screenWidth;
                        int ly = (1.0f - lp.y * invW) * 0.5f * screenHeight;

                        HPEN hPen = CreatePen(PS_SOLID, 2, RGB(light.color.z, light.color.y, light.color.x));
                        HGDIOBJ oldPen = SelectObject(memDC, hPen);
                        MoveToEx(memDC, lx - 5, ly, NULL); LineTo(memDC, lx + 5, ly);
                        MoveToEx(memDC, lx, ly - 5, NULL); LineTo(memDC, lx, ly + 5);
                        SelectObject(memDC, oldPen); DeleteObject(hPen);
                    }
                }
            }


            if (showUI) {
                int uiX = screenWidth - 250;
                int uiY = 20;

                SetBkMode(memDC, TRANSPARENT);
                SetTextColor(memDC, RGB(255, 255, 255));
                HPEN whitePen = CreatePen(PS_SOLID, 1, RGB(255, 255, 255));
                HBRUSH nullBrush = (HBRUSH)GetStockObject(NULL_BRUSH);
                HGDIOBJ oldP = SelectObject(memDC, whitePen);
                HGDIOBJ oldB = SelectObject(memDC, nullBrush);

                Rectangle(memDC, uiX, uiY, uiX + 230, uiY + 150);
                TextOutA(memDC, uiX + 10, uiY + 10, "--- SCENE SETTINGS ---", 22);
                TextOutA(memDC, uiX + 10, uiY + 125, "[TAB] Switch  [F] Flashlight", 28);

                TextOutA(memDC, uiX + 10, uiY + 40, "Object RGB:", 11);
                Rectangle(memDC, uiX + 100, uiY + 40, uiX + 220, uiY + 60);
                if (uiFocus == 1) TextOutA(memDC, uiX + 85, uiY + 40, ">", 1);
                TextOutA(memDC, uiX + 105, uiY + 42, strObjColor.c_str(), strObjColor.length());

                TextOutA(memDC, uiX + 10, uiY + 80, "Light RGB:", 10);
                Rectangle(memDC, uiX + 100, uiY + 80, uiX + 220, uiY + 100);
                if (uiFocus == 2) TextOutA(memDC, uiX + 85, uiY + 80, ">", 1);
                TextOutA(memDC, uiX + 105, uiY + 82, strLightColor.c_str(), strLightColor.length());

                SelectObject(memDC, oldP); SelectObject(memDC, oldB); DeleteObject(whitePen);
            }


            BitBlt(hdc, 0, 0, screenWidth, screenHeight, memDC, 0, 0, SRCCOPY);
        }
    }


    DeleteObject(memBitmap);
    DeleteDC(memDC);
    ReleaseDC(hwnd, hdc);

    delete[] zBuffer;
    delete[] pixelBuffer;
    return 0;
}//  PBR gamma corection tone mapping (ACES HILL)