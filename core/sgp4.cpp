#include "sgp4.h"

#include <cmath>
#include <cstdlib>
#include <string>

#include "civil_time.h"

namespace tablica {
namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2 * kPi;
constexpr double kDeg = kPi / 180;
// WGS-72.
constexpr double kEarthRadiusKm = 6378.135;
constexpr double kMu = 398600.8;
constexpr double kJ2 = 0.001082616;
constexpr double kJ3 = -0.00000253881;
constexpr double kJ4 = -0.00000165597;
constexpr double kJ3OverJ2 = kJ3 / kJ2;
// WGS-84, do przeliczenia na szerokość geograficzną.
constexpr double kEllipsoidRadiusKm = 6378.137;
constexpr double kFlattening = 1.0 / 298.257223563;

double xke() { return 60.0 / std::sqrt(kEarthRadiusKm * kEarthRadiusKm * kEarthRadiusKm / kMu); }

bool checksumOk(std::string_view line) {
  int sum = 0;
  for (int i = 0; i < 68; ++i) {
    const char c = line[static_cast<std::size_t>(i)];
    if (c >= '0' && c <= '9') sum += c - '0';
    if (c == '-') sum += 1;
  }
  return line[68] == static_cast<char>('0' + sum % 10);
}

// Pole o stałej szerokości; kolumny liczone od 1, jak w opisie formatu TLE.
bool field(std::string_view line, int from, int to, double& out) {
  std::string text(line.substr(static_cast<std::size_t>(from - 1), static_cast<std::size_t>(to - from + 1)));
  const char* begin = text.c_str();
  char* end = nullptr;
  out = std::strtod(begin, &end);
  if (end == begin || !std::isfinite(out)) return false;
  while (*end == ' ') ++end;
  return *end == '\0';
}

// Gwiezdny czas Greenwich w radianach.
double greenwichSiderealTime(int64_t utcMs) {
  const double centuries =
      static_cast<double>(utcMs - utcMsFromCivil(2000, 1, 1, 12)) / (36525.0 * static_cast<double>(kDayMs));
  double seconds = -6.2e-6 * centuries * centuries * centuries + 0.093104 * centuries * centuries +
                   (876600.0 * 3600 + 8640184.812866) * centuries + 67310.54841;
  double angle = std::fmod(seconds * kDeg / 240.0, kTwoPi);
  return angle < 0 ? angle + kTwoPi : angle;
}

}  // namespace

bool Sgp4::init(std::string_view line1, std::string_view line2) {
  valid_ = false;
  if (line1.size() < 69 || line2.size() < 69 || line1.substr(0, 2) != "1 " || line2.substr(0, 2) != "2 ") {
    return false;
  }
  if (line1.substr(2, 5) != line2.substr(2, 5) || !checksumOk(line1) || !checksumOk(line2)) return false;

  double year = 0, day = 0, mantissa = 0, exponent = 0;
  double inclination = 0, node = 0, eccentricity = 0, perigee = 0, anomaly = 0, revsPerDay = 0;
  if (!field(line1, 19, 20, year) || !field(line1, 21, 32, day) || !field(line1, 54, 59, mantissa) ||
      !field(line1, 60, 61, exponent) || !field(line2, 9, 16, inclination) || !field(line2, 18, 25, node) ||
      !field(line2, 27, 33, eccentricity) || !field(line2, 35, 42, perigee) || !field(line2, 44, 51, anomaly) ||
      !field(line2, 53, 63, revsPerDay)) {
    return false;
  }
  if (year < 0 || year > 99 || day < 0 || day >= 367 || revsPerDay <= 0 || revsPerDay > 20 || eccentricity < 0 ||
      inclination < 0 || inclination > 180 || exponent < -12 || exponent > 9) {
    return false;
  }
  const int fullYear = static_cast<int>(year) + (year < 57 ? 2000 : 1900);
  epochMs_ = utcMsFromCivil(fullYear, 1, 1) +
             static_cast<int64_t>(std::llround((day - 1.0) * static_cast<double>(kDayMs)));
  bstar_ = mantissa * 1e-5 * std::pow(10.0, exponent);
  inclo_ = inclination * kDeg;
  nodeo_ = node * kDeg;
  ecco_ = eccentricity * 1e-7;
  argpo_ = perigee * kDeg;
  mo_ = anomaly * kDeg;
  const double noKozai = revsPerDay * kTwoPi / 1440.0;

  const double eccsq = ecco_ * ecco_;
  const double omeosq = 1.0 - eccsq;
  const double rteosq = std::sqrt(omeosq);
  const double cosio = std::cos(inclo_);
  const double cosio2 = cosio * cosio;
  const double sinio = std::sin(inclo_);

  const double ak = std::pow(xke() / noKozai, 2.0 / 3.0);
  const double d1 = 0.75 * kJ2 * (3.0 * cosio2 - 1.0) / (rteosq * omeosq);
  double del = d1 / (ak * ak);
  const double adel = ak * (1.0 - del * del - del * (1.0 / 3.0 + 134.0 * del * del / 81.0));
  del = d1 / (adel * adel);
  no_ = noKozai / (1.0 + del);
  if (kTwoPi / no_ >= 225.0) return false;  // orbity głębokiego kosmosu wymagają innego modelu

  const double ao = std::pow(xke() / no_, 2.0 / 3.0);
  const double po = ao * omeosq;
  const double con42 = 1.0 - 5.0 * cosio2;
  con41_ = -con42 - cosio2 - cosio2;
  const double posq = po * po;
  const double rp = ao * (1.0 - ecco_);
  if (rp < 1.0) return false;

  simple_ = rp < 220.0 / kEarthRadiusKm + 1.0;
  double sfour = 78.0 / kEarthRadiusKm + 1.0;
  double qzms24 = std::pow((120.0 - 78.0) / kEarthRadiusKm, 4);
  const double perigeeKm = (rp - 1.0) * kEarthRadiusKm;
  if (perigeeKm < 156.0) {
    sfour = perigeeKm < 98.0 ? 20.0 : perigeeKm - 78.0;
    qzms24 = std::pow((120.0 - sfour) / kEarthRadiusKm, 4);
    sfour = sfour / kEarthRadiusKm + 1.0;
  }

  const double pinvsq = 1.0 / posq;
  const double tsi = 1.0 / (ao - sfour);
  eta_ = ao * ecco_ * tsi;
  const double etasq = eta_ * eta_;
  const double eeta = ecco_ * eta_;
  const double psisq = std::fabs(1.0 - etasq);
  const double coef = qzms24 * std::pow(tsi, 4);
  const double coef1 = coef / std::pow(psisq, 3.5);
  const double cc2 = coef1 * no_ *
                     (ao * (1.0 + 1.5 * etasq + eeta * (4.0 + etasq)) +
                      0.375 * kJ2 * tsi / psisq * con41_ * (8.0 + 3.0 * etasq * (8.0 + etasq)));
  cc1_ = bstar_ * cc2;
  const double cc3 = ecco_ > 1.0e-4 ? -2.0 * coef * tsi * kJ3OverJ2 * no_ * sinio / ecco_ : 0.0;
  x1mth2_ = 1.0 - cosio2;
  cc4_ = 2.0 * no_ * coef1 * ao * omeosq *
         (eta_ * (2.0 + 0.5 * etasq) + ecco_ * (0.5 + 2.0 * etasq) -
          kJ2 * tsi / (ao * psisq) *
              (-3.0 * con41_ * (1.0 - 2.0 * eeta + etasq * (1.5 - 0.5 * eeta)) +
               0.75 * x1mth2_ * (2.0 * etasq - eeta * (1.0 + etasq)) * std::cos(2.0 * argpo_)));
  cc5_ = 2.0 * coef1 * ao * omeosq * (1.0 + 2.75 * (etasq + eeta) + eeta * etasq);

  const double cosio4 = cosio2 * cosio2;
  const double temp1 = 1.5 * kJ2 * pinvsq * no_;
  const double temp2 = 0.5 * temp1 * kJ2 * pinvsq;
  const double temp3 = -0.46875 * kJ4 * pinvsq * pinvsq * no_;
  mdot_ = no_ + 0.5 * temp1 * rteosq * con41_ + 0.0625 * temp2 * rteosq * (13.0 - 78.0 * cosio2 + 137.0 * cosio4);
  argpdot_ = -0.5 * temp1 * con42 + 0.0625 * temp2 * (7.0 - 114.0 * cosio2 + 395.0 * cosio4) +
             temp3 * (3.0 - 36.0 * cosio2 + 49.0 * cosio4);
  const double xhdot1 = -temp1 * cosio;
  nodedot_ = xhdot1 + (0.5 * temp2 * (4.0 - 19.0 * cosio2) + 2.0 * temp3 * (3.0 - 7.0 * cosio2)) * cosio;
  omgcof_ = bstar_ * cc3 * std::cos(argpo_);
  xmcof_ = ecco_ > 1.0e-4 ? -(2.0 / 3.0) * coef * bstar_ / eeta : 0.0;
  nodecf_ = 3.5 * omeosq * xhdot1 * cc1_;
  t2cof_ = 1.5 * cc1_;
  const double divisor = std::fabs(cosio + 1.0) > 1.5e-12 ? 1.0 + cosio : 1.5e-12;
  xlcof_ = -0.25 * kJ3OverJ2 * sinio * (3.0 + 5.0 * cosio) / divisor;
  aycof_ = -0.5 * kJ3OverJ2 * sinio;
  delmo_ = std::pow(1.0 + eta_ * std::cos(mo_), 3);
  sinmao_ = std::sin(mo_);
  x7thm1_ = 7.0 * cosio2 - 1.0;

  d2_ = d3_ = d4_ = t3cof_ = t4cof_ = t5cof_ = 0.0;
  if (!simple_) {
    const double cc1sq = cc1_ * cc1_;
    d2_ = 4.0 * ao * tsi * cc1sq;
    const double temp = d2_ * tsi * cc1_ / 3.0;
    d3_ = (17.0 * ao + sfour) * temp;
    d4_ = 0.5 * temp * ao * tsi * (221.0 * ao + 31.0 * sfour) * cc1_;
    t3cof_ = d2_ + 2.0 * cc1sq;
    t4cof_ = 0.25 * (3.0 * d3_ + cc1_ * (12.0 * d2_ + 10.0 * cc1sq));
    t5cof_ = 0.2 * (3.0 * d4_ + 12.0 * cc1_ * d3_ + 6.0 * d2_ * d2_ + 15.0 * cc1sq * (2.0 * d2_ + cc1sq));
  }
  valid_ = true;
  return true;
}

bool Sgp4::positionTeme(double t, double out[3]) const {
  if (!valid_ || !std::isfinite(t)) return false;
  // Wpływ grawitacji i oporu atmosfery narastający od epoki.
  const double xmdf = mo_ + mdot_ * t;
  const double argpdf = argpo_ + argpdot_ * t;
  const double nodedf = nodeo_ + nodedot_ * t;
  double argpm = argpdf;
  double mm = xmdf;
  const double t2 = t * t;
  double nodem = nodedf + nodecf_ * t2;
  double tempa = 1.0 - cc1_ * t;
  double tempe = bstar_ * cc4_ * t;
  double templ = t2cof_ * t2;
  if (!simple_) {
    const double delomg = omgcof_ * t;
    const double delm = xmcof_ * (std::pow(1.0 + eta_ * std::cos(xmdf), 3) - delmo_);
    const double temp = delomg + delm;
    mm = xmdf + temp;
    argpm = argpdf - temp;
    const double t3 = t2 * t;
    const double t4 = t3 * t;
    tempa = tempa - d2_ * t2 - d3_ * t3 - d4_ * t4;
    tempe = tempe + bstar_ * cc5_ * (std::sin(mm) - sinmao_);
    templ = templ + t3cof_ * t3 + t4 * (t4cof_ + t * t5cof_);
  }

  const double am = std::pow(xke() / no_, 2.0 / 3.0) * tempa * tempa;
  if (!(am > 0)) return false;
  double em = ecco_ - tempe;
  if (em >= 1.0 || em < -0.001) return false;
  if (em < 1.0e-6) em = 1.0e-6;
  mm = mm + no_ * templ;
  double xlm = mm + argpm + nodem;
  nodem = std::fmod(nodem, kTwoPi);
  argpm = std::fmod(argpm, kTwoPi);
  xlm = std::fmod(xlm, kTwoPi);
  mm = std::fmod(xlm - argpm - nodem, kTwoPi);

  // Poprawki długookresowe i równanie Keplera.
  const double axnl = em * std::cos(argpm);
  double temp = 1.0 / (am * (1.0 - em * em));
  const double aynl = em * std::sin(argpm) + temp * aycof_;
  const double xl = mm + argpm + nodem + temp * xlcof_ * axnl;
  const double u = std::fmod(xl - nodem, kTwoPi);
  double eo1 = u;
  double sineo1 = 0, coseo1 = 0;
  double step = 9999.9;
  for (int i = 0; i < 10 && std::fabs(step) >= 1.0e-12; ++i) {
    sineo1 = std::sin(eo1);
    coseo1 = std::cos(eo1);
    step = (u - aynl * coseo1 + axnl * sineo1 - eo1) / (1.0 - coseo1 * axnl - sineo1 * aynl);
    if (std::fabs(step) >= 0.95) step = step > 0 ? 0.95 : -0.95;
    eo1 += step;
  }

  // Poprawki krótkookresowe.
  const double ecose = axnl * coseo1 + aynl * sineo1;
  const double esine = axnl * sineo1 - aynl * coseo1;
  const double el2 = axnl * axnl + aynl * aynl;
  const double pl = am * (1.0 - el2);
  if (!(pl > 0)) return false;
  const double rl = am * (1.0 - ecose);
  const double betal = std::sqrt(1.0 - el2);
  temp = esine / (1.0 + betal);
  const double sinu = am / rl * (sineo1 - aynl - axnl * temp);
  const double cosu = am / rl * (coseo1 - axnl + aynl * temp);
  double su = std::atan2(sinu, cosu);
  const double sin2u = (cosu + cosu) * sinu;
  const double cos2u = 1.0 - 2.0 * sinu * sinu;
  const double temp1 = 0.5 * kJ2 / pl;
  const double temp2 = temp1 / pl;
  const double cosip = std::cos(inclo_);
  const double sinip = std::sin(inclo_);
  const double mrt = rl * (1.0 - 1.5 * temp2 * betal * con41_) + 0.5 * temp1 * x1mth2_ * cos2u;
  if (!(mrt >= 1.0)) return false;  // satelita spadł
  su = su - 0.25 * temp2 * x7thm1_ * sin2u;
  const double xnode = nodem + 1.5 * temp2 * cosip * sin2u;
  const double xinc = inclo_ + 1.5 * temp2 * cosip * sinip * cos2u;

  const double sinsu = std::sin(su), cossu = std::cos(su);
  const double snod = std::sin(xnode), cnod = std::cos(xnode);
  const double sini = std::sin(xinc), cosi = std::cos(xinc);
  const double radius = mrt * kEarthRadiusKm;
  out[0] = radius * (-snod * cosi * sinsu + cnod * cossu);
  out[1] = radius * (cnod * cosi * sinsu + snod * cossu);
  out[2] = radius * (sini * sinsu);
  return true;
}

bool Sgp4::subpoint(int64_t utcMs, double& latDeg, double& lonDeg) const {
  double r[3];
  if (!positionTeme(static_cast<double>(utcMs - epochMs_) / static_cast<double>(kMinuteMs), r)) return false;
  const double g = greenwichSiderealTime(utcMs);
  const double x = std::cos(g) * r[0] + std::sin(g) * r[1];
  const double y = -std::sin(g) * r[0] + std::cos(g) * r[1];
  const double equatorial = std::sqrt(x * x + y * y);
  const double e2 = kFlattening * (2.0 - kFlattening);
  double lat = std::atan2(r[2], equatorial);
  for (int i = 0; i < 5; ++i) {
    const double s = std::sin(lat);
    const double c = 1.0 / std::sqrt(1.0 - e2 * s * s);
    lat = std::atan2(r[2] + kEllipsoidRadiusKm * c * e2 * s, equatorial);
  }
  latDeg = lat / kDeg;
  lonDeg = std::atan2(y, x) / kDeg;
  return true;
}

}  // namespace tablica
