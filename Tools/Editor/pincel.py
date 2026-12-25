"""Paletas y pinceladas del estilo pictórico (Paola, 23 dic). Las comparten la zona y los edificios del pueblo."""

# Paletas: sombra, medio y luz (lineales). Pocas y emparentadas: es lo que da unidad a la imagen.
CLIFF = ((0.062, 0.050, 0.058), (0.180, 0.130, 0.098), (0.340, 0.255, 0.175))       # Cantera: ocre tostado
COAST = ((0.058, 0.060, 0.074), (0.155, 0.142, 0.128), (0.300, 0.265, 0.210))       # Costa: gris cálido
STONE = ((0.066, 0.065, 0.072), (0.150, 0.140, 0.124), (0.285, 0.260, 0.212))
PAVING = ((0.105, 0.088, 0.070), (0.195, 0.168, 0.132), (0.300, 0.262, 0.205))      # Losas del camino
ROOF = ((0.070, 0.032, 0.024), (0.165, 0.072, 0.048), (0.250, 0.122, 0.082))        # Teja apagada, sin manchas naranjas
GRASS = ((0.050, 0.092, 0.034), (0.098, 0.160, 0.047), (0.180, 0.225, 0.072))
EARTH = ((0.105, 0.070, 0.048), (0.185, 0.128, 0.082), (0.275, 0.205, 0.132))

SUN_YAW = 78   # Hacia dónde va la luz del sol (grados)

# Ruido y pinceladas propios. «mancha» da un tono por pincelada, con los bordes fundidos.
PINCEL = """
struct Pincel
{
    float2 h2(float2 p) { float3 q = frac(p.xyx * float3(0.1031, 0.1030, 0.0973)); q += dot(q, q.yzx + 33.33); return frac((q.xx + q.yz) * q.zy); }
    float n(float2 p)
    {
        float2 i = floor(p), f = frac(p);
        f = f * f * (3.0 - 2.0 * f);
        return lerp(lerp(h2(i).x, h2(i + float2(1,0)).x, f.x), lerp(h2(i + float2(0,1)).x, h2(i + float2(1,1)).x, f.x), f.y);
    }
    float mancha(float2 p)
    {
        float2 i = floor(p), f = frac(p);
        float total = 0.0, peso = 0.0;
        for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++)
        {
            float2 g = float2(x, y), r = h2(i + g), d = g + r - f;
            float w = exp(-9.0 * dot(d, d));
            total += w * h2(i + g + 57.0).y;
            peso += w;
        }
        return total / max(peso, 1e-4);
    }
    float2 losa(float2 p)  // x: distancia a la junta (0 = en la junta); y: número al azar de la losa
    {
        float2 i = floor(p), f = frac(p);
        float a = 8.0, b = 8.0, quien = 0.0;
        for (int y = -1; y <= 1; y++) for (int x = -1; x <= 1; x++)
        {
            float2 g = float2(x, y);
            float d = length(g + 0.15 + 0.7 * h2(i + g) - f);
            if (d < a) { b = a; a = d; quien = h2(i + g + 91.0).x; } else if (d < b) b = d;
        }
        return float2(b - a, quien);
    }
    float2 sillar(float2 p, float2 medida)  // Hiladas de piedra a matajunta. x: distancia a la junta (m); y: número al azar
    {
        float2 b = p / medida;
        float fila = floor(b.y);
        b.x += 0.5 * fmod(abs(fila), 2.0) + 0.23 * h2(float2(fila, 3.0)).x;
        float2 f = frac(b), d = min(f, 1.0 - f) * medida;
        return float2(min(d.x, d.y), h2(floor(b) + 17.0).x);
    }
    float3 tonos(float t, float3 a, float3 b, float3 c)
    {
        t = saturate(t);
        return t < 0.5 ? lerp(a, b, smoothstep(0.0, 0.5, t)) : lerp(b, c, smoothstep(0.5, 1.0, t));
    }
} k;
"""


def f3(color):
    return "float3(%.4f, %.4f, %.4f)" % tuple(color)
