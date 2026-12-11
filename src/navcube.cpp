//-----------------------------------------------------------------------------
// A compact view navigation cube.
//-----------------------------------------------------------------------------
#include "solvespace.h"

namespace SolveSpace {

namespace {

constexpr double CUBE_SIZE = 24.0;
constexpr double HIT_TOLERANCE = 7.0;

struct CubeFace {
    Vector normal;
    Point2d screen[4];
    double depth;
    RgbaColor color;
};

struct CubeGeometry {
    Point2d vertices[8];
    Vector corners[8];
    CubeFace faces[6];
    Point2d center;
};

Point2d ProjectCubePoint(const Camera &camera, Point2d center, Vector p) {
    return {
        center.x + CUBE_SIZE * p.Dot(camera.projRight),
        center.y - CUBE_SIZE * p.Dot(camera.projUp)
    };
}

CubeGeometry MakeCubeGeometry(const Camera &camera, bool showToolbar) {
    CubeGeometry cube = {};
    cube.center = {
        130.0 + (showToolbar ? 60.0 : 0.0),
        camera.height - 105.0
    };

    for(int i = 0; i < 8; i++) {
        Vector corner = {
            (i & 1) ? 1.0 : -1.0,
            (i & 2) ? 1.0 : -1.0,
            (i & 4) ? 1.0 : -1.0
        };
        cube.corners[i] = corner;
        cube.vertices[i] = ProjectCubePoint(camera, cube.center, corner);
    }

    static const int faceVertices[6][4] = {
        { 5, 7, 3, 1 }, // +X
        { 4, 0, 2, 6 }, // -X
        { 6, 7, 5, 4 }, // +Y
        { 0, 1, 3, 2 }, // -Y
        { 4, 5, 7, 6 }, // +Z
        { 0, 2, 3, 1 }, // -Z
    };
    static const Vector normals[6] = {
        { 1, 0, 0 }, { -1, 0, 0 },
        { 0, 1, 0 }, { 0, -1, 0 },
        { 0, 0, 1 }, { 0, 0, -1 },
    };
    static const RgbaColor colors[6] = {
        { 220, 105, 105, 255 }, { 165, 75, 75, 255 },
        { 105, 190, 110, 255 }, { 75, 145, 80, 255 },
        { 110, 145, 220, 255 }, { 75, 105, 170, 255 },
    };

    Vector towardCamera = camera.projUp.Cross(camera.projRight);
    for(int f = 0; f < 6; f++) {
        CubeFace &face = cube.faces[f];
        face.normal = normals[f];
        face.color = colors[f];
        face.depth = face.normal.Dot(towardCamera);
        for(int i = 0; i < 4; i++) {
            face.screen[i] = cube.vertices[faceVertices[f][i]];
        }
    }

    return cube;
}

bool IsVisible(const CubeFace &face) {
    return face.depth > 0.001;
}

double DistanceToSegment(Point2d p, Point2d a, Point2d b) {
    Point2d ab = { b.x - a.x, b.y - a.y };
    Point2d ap = { p.x - a.x, p.y - a.y };
    double lengthSquared = ab.Dot(ab);
    if(lengthSquared == 0) return p.DistanceTo(a);
    double t = std::max(0.0, std::min(1.0, ap.Dot(ab) / lengthSquared));
    Point2d closest = { a.x + t * ab.x, a.y + t * ab.y };
    return p.DistanceTo(closest);
}

bool PointInFace(Point2d p, const CubeFace &face) {
    bool inside = false;
    for(int i = 0, j = 3; i < 4; j = i++) {
        const Point2d &a = face.screen[i];
        const Point2d &b = face.screen[j];
        if(((a.y > p.y) != (b.y > p.y)) &&
                (p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x)) {
            inside = !inside;
        }
    }
    return inside;
}

Quaternion OrientationForNormal(Vector normal) {
    normal = normal.WithMagnitude(1.0);
    Vector up = { 0, 0, 1 };
    if(fabs(normal.Dot(up)) > 0.95) up = { 0, 1, 0 };
    up = up.Minus(normal.ScaledBy(up.Dot(normal))).WithMagnitude(1.0);
    Vector right = normal.Cross(up).WithMagnitude(1.0);
    return Quaternion::From(right, up);
}

bool CornerIsVisible(const CubeGeometry &cube, Vector corner) {
    for(const CubeFace &face : cube.faces) {
        if(IsVisible(face) && face.normal.Dot(corner) > 0.99) return true;
    }
    return false;
}

bool FeatureIsVisible(const CubeGeometry &cube, int axisA, int signA,
                      int axisB, int signB) {
    for(const CubeFace &face : cube.faces) {
        if(!IsVisible(face)) continue;
        bool matchesA = axisA < 0 ||
            (axisA == 0 ? face.normal.x : axisA == 1 ? face.normal.y : face.normal.z) == signA;
        bool matchesB = axisB < 0 ||
            (axisB == 0 ? face.normal.x : axisB == 1 ? face.normal.y : face.normal.z) == signB;
        if(matchesA && matchesB) return true;
    }
    return false;
}

} // namespace

void DrawNavigationCube(UiCanvas *uiCanvas, const Camera &camera, bool showToolbar) {
    CubeGeometry cube = MakeCubeGeometry(camera, showToolbar);
    Canvas *canvas = uiCanvas->canvas.get();

    for(int depth = 1; depth <= 6; depth++) {
        for(const CubeFace &face : cube.faces) {
            if(!IsVisible(face) || (int)std::round(face.depth * 3.0) + 3 != depth) continue;

            Canvas::Fill fill = {};
            fill.layer = Canvas::Layer::FRONT;
            fill.zIndex = depth;
            fill.color = face.color;
            Canvas::hFill hcf = canvas->GetFill(fill);
            canvas->DrawQuad(
                { face.screen[0].x, face.screen[0].y, 0 },
                { face.screen[1].x, face.screen[1].y, 0 },
                { face.screen[2].x, face.screen[2].y, 0 },
                { face.screen[3].x, face.screen[3].y, 0 }, hcf);
        }
    }

    RgbaColor outline = RgbaColor::From(35, 35, 35);
    Canvas::Stroke stroke = {};
    stroke.layer = Canvas::Layer::FRONT;
    stroke.zIndex = 10;
    stroke.color = outline;
    stroke.width = 2;
    stroke.unit = Canvas::Unit::PX;
    Canvas::hStroke hcs = canvas->GetStroke(stroke);
    for(const CubeFace &face : cube.faces) {
        if(!IsVisible(face)) continue;
        for(int i = 0; i < 4; i++) {
            canvas->DrawLine(
                { face.screen[i].x, face.screen[i].y, 0 },
                { face.screen[(i + 1) % 4].x, face.screen[(i + 1) % 4].y, 0 }, hcs);
        }
    }

    stroke.zIndex = 11;
    stroke.color = RgbaColor::From(255, 255, 255);
    Canvas::hStroke hcsText = canvas->GetStroke(stroke);
    for(const CubeFace &face : cube.faces) {
        if(!IsVisible(face) || face.depth < 0.25) continue;
        double x = 0, y = 0;
        for(const Point2d &point : face.screen) {
            x += point.x / 4.0;
            y += point.y / 4.0;
        }
        std::string label = face.normal.x != 0 ? (face.normal.x > 0 ? "+X" : "-X") :
                            face.normal.y != 0 ? (face.normal.y > 0 ? "+Y" : "-Y") :
                                                 (face.normal.z > 0 ? "+Z" : "-Z");
        canvas->DrawVectorText(label, 12, { x - 8, y + 5, 0 }, { 1, 0, 0 },
                               { 0, 1, 0 }, hcsText);
    }
}

bool NavigationCubeHitTest(const Camera &camera, bool showToolbar, double x, double y,
                           Quaternion *target) {
    CubeGeometry cube = MakeCubeGeometry(camera, showToolbar);
    Point2d point = { x, y };

    // Clicks on vertices and edges select diagonal views.
    for(int i = 0; i < 8; i++) {
        int sx = (cube.corners[i].x > 0) ? 1 : -1;
        int sy = (cube.corners[i].y > 0) ? 1 : -1;
        int sz = (cube.corners[i].z > 0) ? 1 : -1;
        if(!CornerIsVisible(cube, cube.corners[i])) continue;
        if(DistanceToSegment(point, cube.vertices[i], cube.vertices[i]) <= HIT_TOLERANCE) {
            *target = OrientationForNormal({ (double)sx, (double)sy, (double)sz });
            return true;
        }
    }

    for(int axis = 0; axis < 3; axis++) {
        for(int signA : { -1, 1 }) {
            for(int signB : { -1, 1 }) {
                if(!FeatureIsVisible(cube, (axis + 1) % 3, signA,
                                     (axis + 2) % 3, signB)) continue;
                int start = 0;
                for(int bit = 0; bit < 3; bit++) {
                    if(bit == axis) continue;
                    int sign = (bit == (axis + 1) % 3) ? signA : signB;
                    if(sign > 0) start |= 1 << bit;
                }
                int end = start | (1 << axis);
                if(DistanceToSegment(point, cube.vertices[start], cube.vertices[end]) <=
                        HIT_TOLERANCE) {
                    Vector normal = {};
                    if((axis + 1) % 3 == 0) normal.x = signA;
                    else if((axis + 1) % 3 == 1) normal.y = signA;
                    else normal.z = signA;
                    if((axis + 2) % 3 == 0) normal.x = signB;
                    else if((axis + 2) % 3 == 1) normal.y = signB;
                    else normal.z = signB;
                    *target = OrientationForNormal(normal);
                    return true;
                }
            }
        }
    }

    for(const CubeFace &face : cube.faces) {
        if(IsVisible(face) && PointInFace(point, face)) {
            *target = OrientationForNormal(face.normal);
            return true;
        }
    }
    return false;
}

} // namespace SolveSpace
