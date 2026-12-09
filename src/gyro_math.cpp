#include "gyro_math.h"

namespace gyro {
namespace {

constexpr float kGrados = 57.29577951308232f;

Quat conj(const Quat& q) { return {q.w, -q.x, -q.y, -q.z}; }

Quat mul(const Quat& a, const Quat& b) {
    return {a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}

float comp(const Vec3& v, int i) { return i == 0 ? v.x : i == 1 ? v.y : v.z; }

float norma(const Vec3& v) { return std::sqrt(v.x * v.x + v.y * v.y + v.z * v.z); }

}  // namespace

GiroCamara ConversorGiro::actualizar(const Quat& q, const Vec3& vel, float dt, const Vec3& acel) {
    GiroCamara r;
    // Gravedad: media lenta del acelerómetro, solo cuando el mando no acelera mucho.
    const float n = norma(acel);
    if (n > 0.5f && n < 1.5f) {
        const float k = 0.02f;
        gravedad_.x += (acel.x / n - gravedad_.x) * k;
        gravedad_.y += (acel.y / n - gravedad_.y) * k;
        gravedad_.z += (acel.z / n - gravedad_.z) * k;
    }
    if (!hay_previo_) {
        previo_ = q;
        hay_previo_ = true;
        return r;
    }
    // Giro en el sistema del mando entre las dos lecturas: d = previo^-1 * q, como vector de rotación.
    Quat d = mul(conj(previo_), q);
    previo_ = q;
    if (d.w < 0) d = {-d.w, -d.x, -d.y, -d.z};
    const float s = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
    if (s > 1e-9f) {
        const float ang = 2.f * std::atan2(s, d.w) * kGrados;
        r.rot_q = Vec3{d.x / s * ang, d.y / s * ang, d.z / s * ang};
    }
    r.valido = true;
    const Vec3 rot = velocidad ? Vec3{vel.x * dt, vel.y * dt, vel.z * dt} : r.rot_q;  // grados sobre cada eje

    const float cabeceo = comp(rot, eje_cabeceo);
    const int eje_balanceo = 3 - eje_vertical - eje_cabeceo;
    r.guinada_local = comp(rot, eje_vertical) * signo_guinada;
    r.balanceo = comp(rot, eje_balanceo) * signo_guinada;
    float guinada;
    {
        // Espacio del jugador (Jibb Smart): proyecta el giro sobre la gravedad y suma la parte de balanceo
        // con un tope, para que la guiñada no dependa de cómo de inclinado se sujete el mando.
        const float gn = norma(gravedad_);
        const Vec3 g = gn > 0 ? Vec3{gravedad_.x / gn, gravedad_.y / gn, gravedad_.z / gn} : Vec3{0, 1, 0};
        // Guiñada respecto al mundo: el giro proyectado sobre la vertical (la gravedad medida apunta hacia arriba).
        const float mundo = rot.x * g.x + rot.y * g.y + rot.z * g.z;
        // Tope: el giro que no es cabeceo (guiñada y balanceo locales juntos).
        const float total2 = rot.x * rot.x + rot.y * rot.y + rot.z * rot.z;
        const float sin_cabeceo = std::sqrt(std::fmax(0.f, total2 - cabeceo * cabeceo));
        const float relax = 1.41f;
        guinada = std::copysign(std::fmin(std::fabs(mundo) * relax, sin_cabeceo), mundo);
    }
    r.guinada_jugador = guinada * signo_guinada;
    r.guinada = espacio == Espacio::Local ? r.guinada_local : r.guinada_jugador;
    r.cabeceo = cabeceo * signo_cabeceo;
    return r;
}

}  // namespace gyro
