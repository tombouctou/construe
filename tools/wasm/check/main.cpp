// SPDX-License-Identifier: AGPL-3.0-only
// Part of the WebAssembly port of construe (fork). See LICENSE.

// Checks a build of the kernel without a reference build: formulas and properties of correct results.

#include "api/core.h"
#include "api/theme_host.h"
#include "api_elements/elements.h"
#include "api_local/local_session.h"
#include "base_error/log.h"
#include "kernel/algorithms.h"
#include "kernel/kernel.h"
#include "kernel/profile_build.h"
#include "regen/part_model.h"
#include "regen/results.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <random>
#include <string>
#include <vector>

using namespace construe;
using kernel::BoolKind;
using kernel::Shape;

namespace {

constexpr double PI = 3.14159265358979323846;
constexpr double VOLUME_TOL = 1e-6;

int checks = 0, failures = 0;
double worst = 0;
std::atomic<int> occtWarnings{0}, degeneratedNotes{0};

void fail(const std::string& what) {
    ++failures;
    std::printf("FAIL %s\n", what.c_str());
}

std::string text(const Error& e) {
    std::string s = e.code;
    for (const auto& [k, v] : e.params) {
        if (const auto* t = std::get_if<std::string>(&v)) s += " " + k + "=" + *t;
        if (const auto* d = std::get_if<double>(&v)) s += " " + k + "=" + std::to_string(*d);
    }
    return s;
}

void near(const std::string& what, double actual, double expected, double scale, double tol = VOLUME_TOL) {
    ++checks;
    const double err = std::abs(actual - expected) / scale;
    if (tol == VOLUME_TOL) worst = std::max(worst, std::isfinite(err) ? err : 1e300);
    if (err <= tol) return;
    char b[160];
    std::snprintf(b, sizeof b, ": %.12g, expected %.12g, relative error %.2e", actual, expected, err);
    fail(what + b);
}

void truth(const std::string& what, bool ok) {
    ++checks;
    if (!ok) fail(what);
}

// Volume by the divergence theorem and the number of edges that do not close; the points of an edge are shared by
// the meshes of its two faces, so they are compared exactly.
struct MeshCheck {
    double volume = 0;
    int triangles = 0, open = 0, failed = 0;
};
MeshCheck meshCheck(const kernel::Tessellation& t) {
    using Key = std::array<float, 3>;
    std::map<std::pair<Key, Key>, int> edges;
    MeshCheck r;
    r.failed = int(t.failedFaces.size());
    for (const auto& f : t.faces)
        for (size_t i = 0; i + 2 < f.triangles.size(); i += 3) {
            Key k[3];
            Vec3 p[3];
            for (int j = 0; j < 3; ++j) {
                const size_t v = size_t(f.triangles[i + size_t(j)]) * 3;
                for (size_t c = 0; c < 3; ++c) k[j][c] = f.positions[v + c] + 0.0f, p[j][int(c)] = k[j][c];
            }
            r.volume += p[0].dot(p[1].cross(p[2])) / 6;
            ++r.triangles;
            for (int j = 0; j < 3; ++j) {
                const Key &a = k[j], &b = k[(j + 1) % 3];
                if (a == b) continue;
                if (a < b) ++edges[{a, b}];
                else --edges[{b, a}];
            }
        }
    for (const auto& [e, n] : edges) r.open += n != 0;
    return r;
}

void checkMesh(const kernel::Kernel& k, const std::string& what, const Shape& s, const kernel::MassProperties& m) {
    const BBox3 box = k.bbox(s);
    const double chord = std::clamp(box.diagonal().norm() * 1e-3, 1e-3, 1.0);
    auto t = k.tessellate(s, kernel::TessParams(chord, 0.35));
    if (!t) return ++checks, fail(what + ": mesh: " + text(t.error()));
    const MeshCheck c = meshCheck(*t);
    truth(what + ": faces without a mesh: " + std::to_string(c.failed), c.failed == 0);
    truth(what + ": open mesh edges: " + std::to_string(c.open) + " of " + std::to_string(c.triangles) + " triangles", c.open == 0);
    ++checks;
    if (std::abs(c.volume - m.volume) > 2 * chord * m.area + 1e-6 * m.volume)
        fail(what + ": mesh volume " + std::to_string(c.volume) + ", body " + std::to_string(m.volume));
}

// ---- kernel ----

struct Named {
    std::string name;
    Shape shape;
    double volume = 0;
};

class KernelCheck {
public:
    explicit KernelCheck(const kernel::Kernel& k) : k_(k) {}

    void run() {
        const Shape box = add("box", take("box", extrude(rect(20, 30), 40)), 24000);
        near("box: area", k_.massProperties(box).area, 5200, 5200);
        near("box: centroid", (k_.massProperties(box).centroid - Point3(10, 15, 20)).norm(), 0, 1);
        add("cylinder", take("cylinder", extrude(circle({5, 5, 0}, 8), 25)), PI * 64 * 25);
        const Shape sphere = add("sphere", ball(10), 4000 * PI / 3);
        const Shape cone = add("cone", take("cone", revolve(polygon({{0, 0, 0}, {9, 0, 0}, {0, 18, 0}}))), PI * 81 * 18 / 3);
        add("torus", take("torus", revolve(circle({12, 0, 0}, 4))), 2 * PI * PI * 12 * 16);
        const Shape rounded = roundedBox("rounded box", 20, 30, 40, 3);

        // Bodies with degenerated edges (poles, apex): the plane passes beside them, through them, along them.
        const double V = 4000 * PI / 3;
        booleans("sphere, cap with the pole", sphere, block(-20, 6, -20, 20, 30, 20), V, 40 * 40 * 24, PI * 16 * 26 / 3);
        booleans("sphere, half through the poles", sphere, block(0, -20, -20, 20, 20, 20), V, 32000, V / 2);
        booleans("sphere, eighth", sphere, block(0, 0, 0, 20, 20, 20), V, 8000, V / 8);
        const double C = PI * 81 * 6;
        booleans("cone, top with the apex", cone, block(-20, 9, -20, 20, 30, 20), C, 40 * 40 * 21, C / 8);
        booleans("cone, half through the apex", cone, block(0, -5, -20, 20, 30, 20), C, 20 * 35 * 40, C / 2);
        const double R = roundedVolume(20, 30, 40, 3);
        booleans("rounded box, half", rounded, block(-5, -5, -5, 10, 40, 50), R, 15 * 45 * 55, R / 2);
        booleans("rounded box, one corner", rounded, block(10, 15, 20, 30, 40, 50), R, 20 * 25 * 30, R / 8);
        booleans("spheres", sphere, moved(ball(10), {7, 0, 0}), V, V, PI * 47 * 13 * 13 / 12);
        const Shape c1 = take("cylinder x", extrude(circle({0, 0, -15}, 5, -15), 30));
        booleans("crossed cylinders", c1, take("rotated", k_.transform(c1, turn({1, 0, 0}, PI / 2))), PI * 750, PI * 750, 16 * 125.0 / 3);

        fillOfReconstruction();
        pairs();
        exchange();
    }

private:
    const kernel::Kernel& k_;
    std::vector<Named> bodies_;

    Shape take(const std::string& what, Result<kernel::OpResult> r) {
        ++checks;
        if (r) return r->shape;
        fail(what + ": " + text(r.error()));
        return {};
    }
    Shape add(const std::string& name, const Shape& s, double volume) {
        if (s.null()) return s;
        body(name, s, volume, volume);
        bodies_.push_back({name, s, volume});
        return s;
    }
    void body(const std::string& what, const Shape& s, double volume, double scale) {
        const auto m = k_.massProperties(s);
        near(what + ": volume", m.volume, volume, scale);
        valid(what, s);
        checkMesh(k_, what, s, m);
    }
    void valid(const std::string& what, const Shape& s) {
        const auto v = k_.checkValidity(s);
        std::string issues;
        for (const auto& i : v.issues) issues += " " + i;
        truth(what + ": invalid:" + issues, v.valid);
    }

    static kernel::Profile polygon(const std::vector<Point3>& p) { return kernel::polygonProfile(Plane{}, p); }
    static kernel::Profile rect(double a, double b) { return polygon({{0, 0, 0}, {a, 0, 0}, {a, b, 0}, {0, b, 0}}); }
    static kernel::Profile circle(const Point3& c, double r, double z = 0) {
        kernel::Profile p;
        p.plane.origin.z() = z;
        kernel::Segment3 s;
        s.id = "c1";
        s.kind = kernel::Segment3::Kind::Circle;
        s.center = c;
        s.radius = r;
        p.outer.segments.push_back(s);
        return p;
    }
    Result<kernel::OpResult> extrude(const kernel::Profile& p, double depth) const {
        kernel::Extent e;
        e.depth = depth;
        return k_.extrude(p, e, false);
    }
    Result<kernel::OpResult> revolve(const kernel::Profile& p) const {
        return k_.revolve(p, kernel::Axis{Point3::Zero(), Vec3::UnitY()}, kernel::RevolveExtent{});
    }
    Shape ball(double r) {
        kernel::Profile p;
        kernel::Segment3 arc, line;
        arc.id = "a1";
        arc.kind = kernel::Segment3::Kind::Arc;
        arc.start = {0, -r, 0};
        arc.end = {0, r, 0};
        arc.radius = r;
        line.id = "l1";
        line.p1 = arc.end;
        line.p2 = arc.start;
        p.outer.segments = {arc, line};
        return take("sphere", revolve(p));
    }
    static kernel::Motion turn(const Vec3& axis, double angle, const Vec3& t = Vec3::Zero()) {
        const Eigen::Matrix3d m = Eigen::AngleAxisd(angle, axis.normalized()).toRotationMatrix();
        kernel::Motion r;
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j) r.r[size_t(i * 3 + j)] = m(i, j);
        r.t = t;
        return r;
    }
    Shape moved(const Shape& s, const Vec3& t) {
        if (s.null()) return s;
        kernel::Motion m;
        m.t = t;
        return take("move", k_.transform(s, m));
    }
    Shape block(double x0, double y0, double z0, double x1, double y1, double z1) {
        return moved(take("block", extrude(rect(x1 - x0, y1 - y0), z1 - z0)), {x0, y0, z0});
    }
    static double roundedVolume(double a, double b, double c, double r) {
        const double x = a - 2 * r, y = b - 2 * r, z = c - 2 * r;
        return x * y * z + 2 * r * (x * y + y * z + x * z) + PI * r * r * (x + y + z) + 4 * PI * r * r * r / 3;
    }
    Shape roundedBox(const std::string& name, double a, double b, double c, double r) {
        const Shape s = take(name, extrude(rect(a, b), c));
        if (s.null()) return s;
        std::vector<kernel::EdgeRef> edges(kernel::canonicalTopology(k_, s).logicalEdges.size());
        for (size_t i = 0; i < edges.size(); ++i) edges[i].edge = int(i);
        truth(name + ": 12 edges", edges.size() == 12);
        const Shape f = take(name + ": fillet", k_.fillet(s, edges, r));
        return add(name, f, roundedVolume(a, b, c, r));
    }

    // Volume of A*B known: all four results are known.
    void booleans(const std::string& what, const Shape& a, const Shape& b, double va, double vb, double common) {
        if (a.null() || b.null()) return;
        const auto m1 = turn({1, 2, 3}, 0.7, {11, -7, 5});
        for (int pass = 0; pass < 2; ++pass) {
            const std::string w = what + (pass ? ", rotated" : "");
            const Shape x = pass ? take(w, k_.transform(a, m1)) : a, y = pass ? take(w, k_.transform(b, m1)) : b;
            if (x.null() || y.null()) return;
            result(w + ": A+B", BoolKind::Union, x, y, va + vb - common, va + vb);
            result(w + ": B+A", BoolKind::Union, y, x, va + vb - common, va + vb);
            result(w + ": A-B", BoolKind::Subtract, x, y, va - common, va + vb);
            result(w + ": B-A", BoolKind::Subtract, y, x, vb - common, va + vb);
            result(w + ": A*B", BoolKind::Intersect, x, y, common, va + vb);
        }
    }
    void result(const std::string& what, BoolKind kind, const Shape& a, const Shape& b, double volume, double scale) {
        const Shape s = take(what, k_.boolean(kind, a, b));
        intact(what + ": first operand", a);
        intact(what + ": second operand", b);
        if (!s.null()) body(what, s, volume, scale);
    }
    // The validity of a shape is computed once and kept, so a damaged operand is seen only on its copy.
    void intact(const std::string& what, const Shape& s) {
        ++checks;
        if (auto r = k_.transform(s, kernel::Motion{}); !r) fail(what + " is damaged: " + text(r.error()));
    }

    // The union of the console example: a box 10x20x30 with 1 mm fillets, whose parts give the warnings of OCCT.
    void fillOfReconstruction() {
        const Shape rounded = roundedBox("example", 10, 20, 30, 1);
        const Shape core = take("example core", extrude(rect(10, 20), 30));
        if (rounded.null() || core.null()) return;
        const double v = roundedVolume(10, 20, 30, 1);
        const int notes = degeneratedNotes, warnings = occtWarnings;
        result("example: A+B", BoolKind::Union, rounded, core, 6000, 6000);
        const Shape corners = take("example: corners", k_.boolean(BoolKind::Subtract, core, rounded));
        if (corners.null()) return;
        body("example: corners", corners, 6000 - v, 6000);
        result("example: rounded + corners", BoolKind::Union, rounded, corners, 6000, 6000);
        std::printf("example: operations with degenerated edges %d, other OCCT warnings %d\n", degeneratedNotes - notes, occtWarnings - warnings);
    }

    // Any two bodies in any position: inclusion-exclusion.
    void pairs() {
        std::mt19937 rnd(20261226);
        auto u = [&](double a, double b) { return a + (b - a) * (double(rnd()) / 4294967295.0); };
        constexpr int POSITIONS = 6;
        for (size_t i = 0; i < bodies_.size(); ++i)
            for (size_t j = i; j < bodies_.size(); ++j)
                for (int n = 0; n < POSITIONS; ++n) {
                    const Named &a = bodies_[i], &b = bodies_[j];
                    const Vec3 axis(u(-1, 1), u(-1, 1), u(-1, 1));
                    const double angle = u(0, 3);
                    const Vec3 shift(u(-8, 8), u(-8, 8), u(-8, 8));
                    const std::string w = a.name + " / " + b.name + " #" + std::to_string(n);
                    const Shape y = take(w, k_.transform(b.shape, turn(axis, angle, shift)));
                    if (y.null()) continue;
                    const Shape c = take(w + ": A*B", k_.boolean(BoolKind::Intersect, a.shape, y));
                    if (c.null()) continue;
                    const double common = k_.counts(c).solids ? k_.massProperties(c).volume : 0;
                    truth(w + ": volume of A*B", common >= 0 && common <= std::min(a.volume, b.volume) * (1 + VOLUME_TOL));
                    const double scale = a.volume + b.volume;
                    result(w + ": A+B", BoolKind::Union, a.shape, y, scale - common, scale);
                    result(w + ": A-B", BoolKind::Subtract, a.shape, y, a.volume - common, scale);
                }
    }

    void exchange() {
        for (const Named& b : bodies_) {
            kernel::StepModel m;
            m.products.resize(1);
            m.products[0].name = "body";
            m.products[0].shape = b.shape;
            const std::string path = "wasm-check.step";
            ++checks;
            if (auto st = k_.writeStep(path, m); !st) {
                fail(b.name + ": STEP: " + text(st.error()));
            } else if (auto r = k_.readStep(path); !r) {
                fail(b.name + ": STEP read: " + text(r.error()));
            } else {
                double v = 0;
                for (const auto& p : r->products)
                    if (p.shape) v += k_.massProperties(*p.shape).volume;
                near(b.name + ": STEP volume", v, b.volume, b.volume);
            }
            std::remove(path.c_str());
            ++checks;
            auto t = k_.shapeToBrep(b.shape);
            if (!t) {
                fail(b.name + ": BREP: " + text(t.error()));
            } else if (auto s = k_.shapeFromBrep(*t); !s) {
                fail(b.name + ": BREP read: " + text(s.error()));
            } else {
                near(b.name + ": BREP volume", k_.massProperties(*s).volume, b.volume, b.volume);
            }
        }
    }
};

// ---- library ----

void checkFile(const std::string& path) {
    const auto t0 = std::chrono::steady_clock::now();
    const int before = failures;
    int bodies = 0, features = 0, warned = 0;
    std::printf("START %s\n", path.c_str());
    std::fflush(stdout);
    auto session = api_local::createSession();
    api::Core core = api::core(*session);
    const kernel::Kernel& k = api::ThemeHost(*session).kernel();
    ++checks;
    if (auto st = core.openDocument(path); !st) {
        fail(path + ": open: " + text(st.error()));
    } else {
        const Json doc = Json::parse(core.documentText());
        for (const auto& e : doc.at("elements")) {
            const std::string id = e.value("id", ""), kind = e.value("kind", ""), w = path + " " + id;
            if (kind != "part" && kind != "assembly") continue;
            ++checks;
            if (auto st = api_elements::of(*session).setActiveElement(id); !st) {
                fail(w + ": activate: " + text(st.error()));
                continue;
            }
            const bool idle = core.waitIdle(120000);
            const auto r = core.regenResult();
            if (!idle || !r || !r->final) {
                fail(w + (idle ? ": no result" : ": rebuild timeout"));
                continue;
            }
            for (const auto& [f, st] : r->featureStatus) {
                ++features, ++checks;
                if (st.status != regen::FeatureStatus::Error && st.status != regen::FeatureStatus::Warning) continue;
                std::string m = w + " " + f + ": " + regen::featureStatusName(st.status);
                for (const auto& x : st.messages) m += " [" + text(x.e) + "]";
                if (st.status == regen::FeatureStatus::Error) fail(m);
                else ++warned, std::printf("WARN %s\n", m.c_str());
            }
            if (kind == "part") truth(w + ": no bodies", !r->final->bodies.empty());
            for (const auto& b : r->final->bodies) {
                ++bodies;
                const std::string bw = w + " " + b.id;
                const auto v = k.checkValidity(b.shape);
                std::string issues;
                for (const auto& i : v.issues) issues += " " + i;
                truth(bw + ": invalid:" + issues, v.valid);
                const auto m = k.massProperties(b.shape);
                truth(bw + ": volume " + std::to_string(m.volume), m.volume > 0);
                checkMesh(k, bw, b.shape, m);
            }
        }
    }
    std::printf("DONE %s bodies=%d features=%d warned=%d failures=%d seconds=%.2f\n", path.c_str(), bodies, features, warned,
                failures - before, std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count());
    std::fflush(stdout);
}

}

int main(int argc, char** argv) {
    const std::string mode = argc > 1 ? argv[1] : "";
    log::setSink([](log::Level level, std::string_view m) {
        if (m.find("degenerated edges without direction") != std::string_view::npos) ++degeneratedNotes;
        if (level < log::Level::Warn) return;
        if (m.find("OCCT warnings") != std::string_view::npos) ++occtWarnings;
        std::printf("LOG %.*s\n", int(m.size()), m.data());
    });
    if (mode == "kernel") {
        auto session = api_local::createSession();
        KernelCheck(api::ThemeHost(*session).kernel()).run();
    } else if (mode == "library" && argc > 2) {
        for (int i = 2; i < argc; ++i) checkFile(argv[i]);
    } else {
        std::printf("usage: construe_wasm_check kernel | library <file.construe>...\n");
        return 2;
    }
    std::printf("TOTAL checks=%d failures=%d worst_volume_error=%.2e degenerated_edge_operations=%d occt_warnings=%d\n", checks, failures,
                worst, int(degeneratedNotes), int(occtWarnings));
    log::setSink({});
    return failures ? 1 : 0;
}
