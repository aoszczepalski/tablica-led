// Reguły z punktu 5 specyfikacji, w tej samej kolejności i z tymi samymi progami co makieta.
#include "f8_traffic.h"

#include <cmath>
#include <cstring>

#include "assets/f8_gen.h"
#include "screens/f8_screen.h"

namespace tablica {
namespace {

constexpr double kPiF = 3.14159265358979323846;
constexpr double kArpLat = 52.1657, kArpLon = 20.9671;     // lotnisko Chopina
constexpr double kKmPerLat = 111.25, kKmPerLon = 68.2;
constexpr double kKnotToMs = 0.5144;
constexpr double kMaxExtrapolation = 20, kFadeSeconds = 10;  // potem samolot gaśnie
constexpr double kLabelSeconds = 12;

double kmBetween(double lat1, double lon1, double lat2, double lon2) {
  return std::hypot((lat1 - lat2) * kKmPerLat, (lon1 - lon2) * kKmPerLon);
}
double fromAirport(const F8Aircraft& a) { return kmBetween(a.latitude, a.longitude, kArpLat, kArpLon); }

// Przesunięcie po kursie z prędkością przez `seconds`.
void moved(const F8Aircraft& a, double seconds, double& lat, double& lon) {
  lat = a.latitude;
  lon = a.longitude;
  if (!(a.speed > 0) || std::isnan(a.track)) return;
  const double metres = a.speed * kKnotToMs * seconds, course = a.track * kPiF / 180;
  lat += std::cos(course) * metres / 111250;
  lon += std::sin(course) * metres / 68200;
}

// Różnica kierunków w stopniach, 0-180.
double turn(double a, double b) { return std::fabs(std::fmod(a - b + 540, 360.0) - 180); }

// Czy leci od lotniska z dokładnością `tolerance` stopni.
bool leaving(const F8Aircraft& a, double tolerance) {
  const double bearing =
      std::atan2((a.longitude - kArpLon) * kKmPerLon, (a.latitude - kArpLat) * kKmPerLat) * 180 / kPiF;
  return !std::isnan(a.track) && turn(a.track, bearing) < tolerance;
}

// Czas do progu pasa w sekundach, gdy samolot jest na podejściu (leży na przedłużeniu osi, leci
// w stronę progu, nie jest dużo pod ścieżką 3 stopni). (x, y): pozycja w diodach.
bool secondsToThreshold(const F8Aircraft& a, double x, double y, double& seconds) {
  if (std::isnan(a.track) || !(a.speed > 0)) return false;
  for (int n = 0; n < 4; ++n) {
    const gen::F8Runway &from = gen::kF8Runways[n], &to = gen::kF8Runways[n ^ 1];
    const double dx = to.x - from.x, dy = to.y - from.y, length = std::hypot(dx, dy);
    const double ux = dx / length, uy = dy / length;
    const double course = std::fmod(std::atan2(dx, -dy) * 180 / kPiF + 360, 360.0);
    if (turn(a.track, course) > 20) continue;
    const double wx = from.x - x, wy = from.y - y;
    const double along = wx * ux + wy * uy, across = std::fabs(wx * uy - wy * ux);
    if (across > 2.5 || along < -12 || along > 70) continue;  // 70 diod to ok. 17 km
    if (!a.ground && a.altitude < along * 20.6 - 300) continue;
    seconds = along * 240 / (a.speed * kKnotToMs);
    return true;
  }
  return false;
}

const F8Snapshot& reading(const F8Traffic& t, int back) {
  return t.history[(t.newest - back + kF8History) % kF8History];
}

const F8Aircraft* find(const F8Snapshot& s, const char* id) {
  for (int i = 0; i < s.count; ++i) {
    if (std::strcmp(s.aircraft[i].id, id) == 0) return &s.aircraft[i];
  }
  return nullptr;
}

bool departedFromAirport(const F8Traffic& t, const char* id) {
  for (const F8Traffic::Flag& f : t.departed) {
    if (f.seen != 0 && std::strcmp(f.id, id) == 0) return true;
  }
  return false;
}

void markDeparted(F8Traffic& t, const char* id) {
  F8Traffic::Flag* slot = &t.departed[0];
  for (F8Traffic::Flag& f : t.departed) {
    if (f.seen != 0 && std::strcmp(f.id, id) == 0) {
      f.seen = t.readings;
      return;
    }
    if (f.seen < slot->seen) slot = &f;  // pusty albo najdawniej widziany
  }
  std::memcpy(slot->id, id, kF8IdSize);
  slot->seen = t.readings;
}

// Filtry rzetelności (5.1): odrzucony odczyt samolotu nie jest rysowany.
bool trusted(const F8Traffic& t, const F8Aircraft& a) {
  if (a.vehicle) return false;
  if (a.ground && !(a.speed > 3)) return false;  // stoi na płycie
  if (!a.ground && std::isnan(a.speed)) return false;
  if (!a.ground && std::isnan(a.altitude)) return false;  // bez wysokości nie wiadomo, co robi
  if (a.speed > 600) return false;                        // błąd namiaru
  if (a.positionAge > 30) return false;
  if (t.size > 1) {  // skok o ponad 3 km od miejsca przewidzianego z poprzedniego odczytu
    const F8Snapshot& previous = reading(t, 1);
    if (const F8Aircraft* p = find(previous, a.id)) {
      const double interval = static_cast<double>(reading(t, 0).receivedMs - previous.receivedMs) / 1000;
      double lat = 0, lon = 0;
      moved(*p, interval, lat, lon);
      if (kmBetween(lat, lon, a.latitude, a.longitude) > 3) return false;
    }
  }
  return true;
}

F8Kind kindOf(const F8Traffic& t, const F8Aircraft& a, double x, double y) {
  if (a.ground) return F8Kind::kTaxi;
  const bool climbing = a.verticalRate > 300, descending = a.verticalRate < -200;
  // Rozbieg z transponderem już w trybie lotu.
  if (!descending && a.altitude < 500 && a.speed > 40 && fromAirport(a) < 4) return F8Kind::kDeparture;
  if (climbing && a.altitude < 6000 && fromAirport(a) < 20 && leaving(a, 70) && departedFromAirport(t, a.id)) {
    return F8Kind::kDeparture;
  }
  double seconds = 0;
  if (descending && a.altitude < 6000 && secondsToThreshold(a, x, y, seconds)) return F8Kind::kArrival;
  return F8Kind::kOverflight;
}

// Chwila odlotu, od której zapala się napis: w powietrzu, nisko, wznosi się, blisko i oddala się.
bool takingOff(const F8Aircraft& a) {
  return !a.ground && a.altitude < 2500 && a.verticalRate > 300 && fromAirport(a) < 8 && leaving(a, 70);
}

// Miasto tylko po regule EPWA; w każdym innym przypadku nic nie zgadujemy.
void cityFor(F8Label& label, F8RouteLookup routes, const void* context) {
  label.city[0] = 0;
  F8Route route;
  if (routes == nullptr || !routes(context, label.callsign, route)) return;
  if (label.departure && std::strcmp(route.origin, "EPWA") == 0) {
    std::memcpy(label.city, route.destinationCity, kF8CitySize);
  } else if (!label.departure && std::strcmp(route.destination, "EPWA") == 0) {
    std::memcpy(label.city, route.originCity, kF8CitySize);
  }
  label.city[kF8CitySize - 1] = 0;
}

void displayName(const F8Aircraft& a, char* out) {
  if (a.callsign[0] != 0) {
    std::memcpy(out, a.callsign, kF8CallSize);
    return;
  }
  int i = 0;
  for (; i < kF8CallSize - 1 && a.id[i] != 0; ++i) {
    const char c = a.id[i];
    out[i] = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
  }
  out[i] = 0;
}

// Znak z liter bez diakrytyków; zwraca 0 dla znaków, których czcionka nie ma.
char plain(uint32_t code) {
  if (code < 128) {
    const char c = static_cast<char>(code);
    if (c >= 'a' && c <= 'z') return static_cast<char>(c - 'a' + 'A');
    if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == ' ' || c == '-' || c == '.' || c == '\'') return c;
    return c == '/' || c == '(' || c == ')' ? ' ' : 0;
  }
  struct Range {
    uint32_t from, to;
    char letter;
  };
  static const Range ranges[] = {
      {0x00C0, 0x00C6, 'A'}, {0x00C7, 0x00C7, 'C'}, {0x00C8, 0x00CB, 'E'}, {0x00CC, 0x00CF, 'I'},
      {0x00D0, 0x00D0, 'D'}, {0x00D1, 0x00D1, 'N'}, {0x00D2, 0x00D6, 'O'}, {0x00D8, 0x00D8, 'O'},
      {0x00D9, 0x00DC, 'U'}, {0x00DD, 0x00DD, 'Y'}, {0x00DF, 0x00DF, 'S'}, {0x00E0, 0x00E6, 'A'},
      {0x00E7, 0x00E7, 'C'}, {0x00E8, 0x00EB, 'E'}, {0x00EC, 0x00EF, 'I'}, {0x00F0, 0x00F0, 'D'},
      {0x00F1, 0x00F1, 'N'}, {0x00F2, 0x00F6, 'O'}, {0x00F8, 0x00F8, 'O'}, {0x00F9, 0x00FC, 'U'},
      {0x00FD, 0x00FF, 'Y'}, {0x0100, 0x0105, 'A'}, {0x0106, 0x010D, 'C'}, {0x010E, 0x0111, 'D'},
      {0x0112, 0x011B, 'E'}, {0x011C, 0x0123, 'G'}, {0x0124, 0x0127, 'H'}, {0x0128, 0x0131, 'I'},
      {0x0134, 0x0135, 'J'}, {0x0136, 0x0138, 'K'}, {0x0139, 0x0142, 'L'}, {0x0143, 0x014B, 'N'},
      {0x014C, 0x0153, 'O'}, {0x0154, 0x0159, 'R'}, {0x015A, 0x0161, 'S'}, {0x0162, 0x0167, 'T'},
      {0x0168, 0x0173, 'U'}, {0x0174, 0x0175, 'W'}, {0x0176, 0x0178, 'Y'}, {0x0179, 0x017E, 'Z'},
      {0x0218, 0x0219, 'S'}, {0x021A, 0x021B, 'T'},
  };
  for (const Range& r : ranges) {
    if (code >= r.from && code <= r.to) return r.letter;
  }
  return 0;
}

}  // namespace

const char* f8KindName(F8Kind kind) {
  switch (kind) {
    case F8Kind::kTaxi: return "kolowanie";
    case F8Kind::kDeparture: return "odlot";
    case F8Kind::kArrival: return "przylot";
    case F8Kind::kOverflight: break;
  }
  return "przelot";
}

void f8CityName(const char* icao, const char* municipality, char* out) {
  int low = 0, high = gen::kF8CityCount - 1;
  while (icao != nullptr && low <= high) {
    const int middle = (low + high) / 2;
    const int order = std::strcmp(icao, gen::kF8Cities[middle].icao);
    if (order == 0) {
      std::strncpy(out, gen::kF8Cities[middle].name, kF8CitySize - 1);
      out[kF8CitySize - 1] = 0;
      return;
    }
    if (order < 0) high = middle - 1;
    else low = middle + 1;
  }
  int length = 0;
  const auto* p = reinterpret_cast<const unsigned char*>(municipality != nullptr ? municipality : "");
  while (*p != 0 && length < kF8CitySize - 1) {
    uint32_t code = *p++;
    if (code >= 0xC0) {  // UTF-8
      const int extra = code >= 0xF0 ? 3 : code >= 0xE0 ? 2 : 1;
      code &= 0x3F >> extra;
      for (int i = 0; i < extra && (*p & 0xC0) == 0x80; ++i) code = (code << 6) | (*p++ & 0x3F);
    }
    const char c = plain(code);
    if (c != 0 && !(c == ' ' && (length == 0 || out[length - 1] == ' '))) out[length++] = c;
  }
  while (length > 0 && out[length - 1] == ' ') --length;
  out[length] = 0;
}

double f8LabelBrightness(double age) {
  if (age < 1.2) return static_cast<int64_t>(std::floor(age * 6)) % 2 ? 1.0 : 0.25;
  if (age > 10) return (kLabelSeconds - age) / 2 > 0 ? (kLabelSeconds - age) / 2 : 0.0;
  return 1.0;
}

void f8Clear(F8Traffic& t) {
  t.size = 0;
  t.newest = -1;
  t.readings = 0;
  for (F8Traffic::Flag& f : t.departed) f = F8Traffic::Flag{};
}

void f8Add(F8Traffic& t, const F8Snapshot& snapshot) {
  t.newest = (t.newest + 1) % kF8History;
  t.history[t.newest] = snapshot;
  if (t.history[t.newest].count > kF8MaxAircraft) t.history[t.newest].count = kF8MaxAircraft;
  if (t.size < kF8History) ++t.size;
  ++t.readings;
  // Znacznik "wystartował z Okęcia" (5.4).
  const F8Snapshot& now = reading(t, 0);
  for (int i = 0; i < now.count; ++i) {
    const F8Aircraft& a = now.aircraft[i];
    const bool climbing = a.verticalRate > 300;
    const bool seenBefore = t.size > 1 && find(reading(t, 1), a.id) != nullptr;
    if ((a.ground && fromAirport(a) < 4) || (a.altitude < 1500 && climbing && fromAirport(a) < 5) ||
        (!seenBefore && a.altitude < 5000 && climbing && fromAirport(a) < 15 && leaving(a, 60))) {
      markDeparted(t, a.id);
    }
  }
}

void f8Evaluate(const F8Traffic& t, int64_t nowMs, F8RouteLookup routes, const void* context, F8View& out) {
  out.count = 0;
  out.labelCount = 0;
  out.lastDataMs = -1;
  if (t.size == 0) return;
  const F8Snapshot& latest = reading(t, 0);
  out.lastDataMs = latest.receivedMs;
  const double elapsed = nowMs > latest.receivedMs ? static_cast<double>(nowMs - latest.receivedMs) / 1000 : 0;
  F8Label found[kF8MaxAircraft];
  int foundPlane[kF8MaxAircraft];
  int labels = 0;
  for (int i = 0; i < latest.count; ++i) {
    const F8Aircraft& a = latest.aircraft[i];
    if (!trusted(t, a)) continue;
    const double age = (std::isnan(a.positionAge) ? 0 : a.positionAge) + elapsed;
    if (age > kMaxExtrapolation + kFadeSeconds) continue;  // za stary: nie zgadujemy dalej
    F8Plane& plane = out.planes[out.count];
    plane = F8Plane();
    double lat = 0, lon = 0;
    moved(a, age < kMaxExtrapolation ? age : kMaxExtrapolation, lat, lon);
    plane.x = f8MapX(lon);
    plane.y = f8MapY(lat);
    plane.kind = kindOf(t, a, plane.x, plane.y);
    plane.strength = age > kMaxExtrapolation ? (kMaxExtrapolation + kFadeSeconds - age) / kFadeSeconds : 1;
    displayName(a, plane.name);
    for (int back = 1; back <= 3 && back < t.size; ++back) {
      if (const F8Aircraft* old = find(reading(t, back), a.id)) {
        plane.trailX[plane.trailCount] = f8MapX(old->longitude);
        plane.trailY[plane.trailCount] = f8MapY(old->latitude);
        ++plane.trailCount;
      }
    }
    double seconds = 0;
    const bool approaching = secondsToThreshold(a, plane.x, plane.y, seconds);
    // Trasa przyda się: kołuje na Okęciu, podchodzi do lądowania albo właśnie startuje (6.2).
    plane.wantsRoute = a.callsign[0] != 0 && ((a.ground && fromAirport(a) < 4) || (approaching && seconds < 180) ||
                                              plane.kind == F8Kind::kDeparture);
    F8Label label;
    bool has = false;
    if (takingOff(a)) {
      int back = 0;  // od którego odczytu warunek jest spełniony
      while (back + 1 < t.size) {
        const F8Aircraft* old = find(reading(t, back + 1), a.id);
        if (old == nullptr || !takingOff(*old)) break;
        ++back;
      }
      label.departure = true;
      label.age = static_cast<double>(nowMs - reading(t, back).receivedMs) / 1000;
      has = label.age < kLabelSeconds;
    } else if (plane.kind == F8Kind::kArrival || (plane.kind == F8Kind::kTaxi && a.speed > 40)) {
      // Od 8 s przed progiem do 4 s po nim.
      if (approaching && seconds < 8 && seconds > -4) {
        label.age = 8 - seconds;
        has = true;
      }
    }
    if (has) {
      std::memcpy(label.callsign, plane.name, kF8CallSize);
      cityFor(label, routes, context);
      // Najmłodsze najpierw; przy równym wieku kolejność z odczytu.
      int at = labels;
      while (at > 0 && found[at - 1].age > label.age) {
        found[at] = found[at - 1];
        foundPlane[at] = foundPlane[at - 1];
        --at;
      }
      found[at] = label;
      foundPlane[at] = out.count;
      ++labels;
    }
    // Plynny ruch: rodzaj, trasa i napisy powyzej liczono z surowej pozycji nowego odczytu, a rysowana
    // pozycja dochodzi do niej stopniowo z miejsca, w ktorym samolot byl wedlug poprzedniego odczytu.
    if (elapsed < kF8SmoothSeconds && t.size > 1) {
      const F8Snapshot& before = reading(t, 1);
      if (const F8Aircraft* old = find(before, a.id)) {
        const double oldAge = (std::isnan(old->positionAge) ? 0 : old->positionAge) +
                              static_cast<double>(nowMs - before.receivedMs) / 1000;
        if (oldAge <= kMaxExtrapolation + kFadeSeconds) {
          double oldLat = 0, oldLon = 0;
          moved(*old, oldAge < kMaxExtrapolation ? oldAge : kMaxExtrapolation, oldLat, oldLon);
          const double weight = elapsed / kF8SmoothSeconds;
          plane.x = f8MapX(oldLon) + (plane.x - f8MapX(oldLon)) * weight;
          plane.y = f8MapY(oldLat) + (plane.y - f8MapY(oldLat)) * weight;
        }
      }
    }
    ++out.count;
  }
  for (int i = 0; i < labels && i < kF8MaxLabels; ++i) {
    out.labels[out.labelCount++] = found[i];
    out.planes[foundPlane[i]].labelled = true;
  }
}

}  // namespace tablica
