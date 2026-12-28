#include <math.h>
#define NEED_TGAMMA

double Iq(double q, double rg, double porod_exp);

#pragma acc routine seq
double Iq(double q, double rg, double porod_exp) {
    double usub = pow(q * rg, 2) * (2.0 / porod_exp + 1.0) * (2.0 / porod_exp + 2.0) / 6.0;
    double upow = pow(usub, -0.5 * porod_exp);
    double gamma_1 = tgamma(0.5 * porod_exp);
    double gamma_2 = tgamma(porod_exp);
    double gammainc_1 = sas_gammainc(0.5 * porod_exp, usub);
    double gammainc_2 = sas_gammainc(porod_exp, usub);
    double result = porod_exp * upow * (gamma_1 * gammainc_1 - upow * gamma_2 * gammainc_2);
    if (q <= 0) {
        result = 1.0;
    }
    return result;
}

