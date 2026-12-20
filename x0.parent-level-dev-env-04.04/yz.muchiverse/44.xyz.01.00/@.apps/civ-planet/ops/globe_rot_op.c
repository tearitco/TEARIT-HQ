/* globe_rot_op: checks the GPU shader globe local-space rotation formula.
 * Normalises n, builds bv = (bn.z, 0, -bn.x) and bk = 1/max(1+bn.y, 1e-3),
 * then prints local = w - cross(bv,w) + cross(bv, cross(bv,w))*bk as "LOCAL x y z".
 */
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

typedef struct {
    double x, y, z;
} vec3;

static vec3 cross(vec3 a, vec3 b)
{
    vec3 r;
    r.x = a.y * b.z - a.z * b.y;
    r.y = a.z * b.x - a.x * b.z;
    r.z = a.x * b.y - a.y * b.x;
    return r;
}

static int parse_number(const char *s, double *out)
{
    char *end;
    double v;

    if (*s == '\0')
        return 0;
    v = strtod(s, &end);
    if (end == s || *end != '\0')
        return 0;
    *out = v;
    return 1;
}

int main(int argc, char **argv)
{
    double v[6];
    vec3 n, w, bn, bv, t, u, local;
    double len, bk;
    int i;

    if (argc != 7)
        return 2;
    for (i = 0; i < 6; i++) {
        if (!parse_number(argv[i + 1], &v[i]))
            return 2;
    }

    n.x = v[0]; n.y = v[1]; n.z = v[2];
    w.x = v[3]; w.y = v[4]; w.z = v[5];

    len = sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
    if (len < 1e-9)
        return 2;   /* hand fix: a zero normal has no direction (the worker divided by zero) */
    bn.x = n.x / len;
    bn.y = n.y / len;
    bn.z = n.z / len;

    bv.x = bn.z;
    bv.y = 0.0;
    bv.z = -bn.x;

    bk = 1.0 / fmax(1.0 + bn.y, 1e-3);

    t = cross(bv, w);
    u = cross(bv, t);

    local.x = w.x - t.x + u.x * bk;
    local.y = w.y - t.y + u.y * bk;
    local.z = w.z - t.z + u.z * bk;

    printf("LOCAL %.3f %.3f %.3f\n", local.x, local.y, local.z);
    return 0;
}
