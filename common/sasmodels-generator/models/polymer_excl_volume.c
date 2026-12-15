#include <math.h>
#define NEED_TGAMMA

double tgammainc(double a, double x);
double Iq(double q, double rg, double porod_exp);

#pragma acc routine seq
double tgammainc(double a, double x)
{
    // Regularized lower incomplete gamma function P(a, x), as
    // scipy.special.gammainc: series for x < a + 1, else 1 - Q(a, x) with
    // the continued fraction for Q (modified Lentz)
    const double eps = 1e-15, tiny = 1e-300;
    if (x <= 0.0)
        return 0.0;
    const double prefactor = exp(a * log(x) - x) / tgamma(a);
    if (x < a + 1.0) {
        double ap = a, del = 1.0 / a, sum = del;
        for (int n = 0; n < 1000 && fabs(del) > fabs(sum) * eps; n++) {
            ap += 1.0;
            del *= x / ap;
            sum += del;
        }
        return sum * prefactor;
    }
    double b = x + 1.0 - a, c = 1.0 / tiny, d = 1.0 / b, h = d;
    for (int i = 1; i < 1000; i++) {
        const double an = -i * (i - a);
        b += 2.0;
        d = an * d + b;
        if (fabs(d) < tiny)
            d = tiny;
        c = b + an / c;
        if (fabs(c) < tiny)
            c = tiny;
        d = 1.0 / d;
        const double del = d * c;
        h *= del;
        if (fabs(del - 1.0) < eps)
            break;
    }
    return 1.0 - prefactor * h;
}
    
#pragma acc routine seq
double Iq(double q, double rg, double porod_exp) {
    double usub = pow(q * rg, 2) * (2.0 / porod_exp + 1.0) * (2.0 / porod_exp + 2.0) / 6.0;
    double upow = pow(usub, -0.5 * porod_exp);
    double gamma_1 = tgamma(0.5 * porod_exp);
    double gamma_2 = tgamma(porod_exp);
    double gammainc_1 = tgammainc(0.5 * porod_exp, usub);
    double gammainc_2 = tgammainc(porod_exp, usub);
    double result = porod_exp * upow * (gamma_1 * gammainc_1 - upow * gamma_2 * gammainc_2);
    if (q <= 0) {
        result = 1.0;
    }
    return result;
}

