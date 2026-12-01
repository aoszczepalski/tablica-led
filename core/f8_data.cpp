#include "f8_data.h"

#include <cmath>
#include <cstring>

#include "json_reader.h"

namespace tablica {
namespace {

constexpr double kMissing = NAN;

void copyText(const std::string& from, char* to, int size) {
  int length = 0;
  for (const char c : from) {
    if (length == size - 1) break;
    // Tylko drukowalne ASCII: znaki spoza czcionki i tak byłyby spacją.
    if (c >= ' ' && c <= '~') to[length++] = c >= 'a' && c <= 'z' ? static_cast<char>(c - 'a' + 'A') : c;
  }
  while (length > 0 && to[length - 1] == ' ') --length;
  to[length] = 0;
}

void copyId(const std::string& from, char* to) {
  std::strncpy(to, from.c_str(), kF8IdSize - 1);
  to[kF8IdSize - 1] = 0;
}

bool isVehicle(const std::string& source, const std::string& category) {
  return source == "adsb_icao_nt" || (!category.empty() && category[0] == 'C');
}

void number(JsonReader& r, double& out) {
  double value = 0;
  if (r.number(value) && std::isfinite(value)) out = value;
}

F8Aircraft empty() {
  F8Aircraft a;
  a.latitude = a.longitude = kMissing;
  a.altitude = a.speed = a.track = a.verticalRate = a.positionAge = kMissing;
  return a;
}

}  // namespace

bool parseF8Reply(std::string_view text, int64_t receivedMs, F8Snapshot& out) {
  JsonReader r(text);
  out.receivedMs = receivedMs;
  out.count = 0;
  bool list = false;
  double distance[kF8MaxAircraft];
  r.object([&](std::string_view key) {
    if (key != "ac" && key != "aircraft") return;
    list = r.array([&]() {
      F8Aircraft a = empty();
      std::string id, flight, source, category;
      double calculated = kMissing, geometric = kMissing, dst = 1e9;
      r.object([&](std::string_view field) {
        if (field == "hex") r.string(id);
        else if (field == "flight") r.string(flight);
        else if (field == "type") r.string(source);
        else if (field == "category") r.string(category);
        else if (field == "lat") number(r, a.latitude);
        else if (field == "lon") number(r, a.longitude);
        else if (field == "alt_baro") {
          // Liczba albo napis "ground".
          double value = 0;
          JsonReader copy = r;
          std::string word;
          if (copy.string(word)) {
            r = copy;
            if (word == "ground") a.ground = true, a.altitude = -1;
          } else if (r.number(value)) {
            a.altitude = value;
          }
        } else if (field == "gs") number(r, a.speed);
        else if (field == "track") number(r, a.track);
        else if (field == "calc_track") number(r, calculated);
        else if (field == "baro_rate") number(r, a.verticalRate);
        else if (field == "geom_rate") number(r, geometric);
        else if (field == "seen_pos") number(r, a.positionAge);
        else if (field == "dst") number(r, dst);
      });
      if (id.empty() || std::isnan(a.latitude) || std::isnan(a.longitude)) return;
      copyId(id, a.id);
      copyText(flight, a.callsign, kF8CallSize);
      a.vehicle = isVehicle(source, category);
      if (std::isnan(a.track)) a.track = calculated;
      if (std::isnan(a.verticalRate)) a.verticalRate = geometric;
      if (out.count < kF8MaxAircraft) {
        distance[out.count] = dst;
        out.aircraft[out.count++] = a;
        return;
      }
      int farthest = 0;
      for (int i = 1; i < kF8MaxAircraft; ++i) {
        if (distance[i] > distance[farthest]) farthest = i;
      }
      if (dst < distance[farthest]) {
        distance[farthest] = dst;
        out.aircraft[farthest] = a;
      }
    });
  });
  return r.ok() && list;
}

bool parseF8RouteReply(std::string_view text, F8Route& out) {
  JsonReader r(text);
  std::string origin, destination, originTown, destinationTown;
  const auto airport = [&r](std::string& code, std::string& town) {
    r.object([&](std::string_view field) {
      if (field == "icao_code") r.string(code);
      else if (field == "municipality") r.string(town);
    });
  };
  r.object([&](std::string_view key) {
    if (key != "response") return;
    r.object([&](std::string_view inner) {
      if (inner != "flightroute") return;
      r.object([&](std::string_view part) {
        if (part == "origin") airport(origin, originTown);
        else if (part == "destination") airport(destination, destinationTown);
      });
    });
  });
  if (!r.ok() || origin.size() != 4 || destination.size() != 4) return false;
  out = F8Route();
  copyText(origin, out.origin, 5);
  copyText(destination, out.destination, 5);
  f8CityName(out.origin, originTown.c_str(), out.originCity);
  f8CityName(out.destination, destinationTown.c_str(), out.destinationCity);
  return true;
}

bool parseF8Recording(std::string_view text, F8Recording& out) {
  out = F8Recording();
  struct Meta {
    std::string id, callsign, source, category;
  };
  std::vector<Meta> known;
  JsonReader first(text);
  first.object([&](std::string_view key) {
    if (key == "t0") {
      double value = 0;
      if (first.number(value)) out.startMs = static_cast<int64_t>(value);
    } else if (key == "krok_s") {
      double value = 0;
      if (first.number(value) && value >= 1 && value <= 600) out.stepMs = static_cast<int64_t>(value * 1000);
    } else if (key == "ac") {
      first.object([&](std::string_view id) {
        Meta m;
        m.id = std::string(id);
        int n = 0;
        first.array([&]() {
          std::string* fields[3] = {&m.callsign, &m.source, &m.category};
          if (n < 3) first.string(*fields[n]);
          ++n;
        });
        known.push_back(m);
      });
    }
  });
  JsonReader second(text);
  second.object([&](std::string_view key) {
    if (key != "s") return;
    second.array([&]() {
      out.readings.emplace_back();
      const bool read = second.array([&]() {
        std::string id;
        double values[7] = {kMissing, kMissing, kMissing, kMissing, kMissing, kMissing, kMissing};
        int n = 0;
        second.array([&]() {
          if (n == 0) second.string(id);
          else if (n <= 7) number(second, values[n - 1]);
          ++n;
        });
        if (id.empty() || std::isnan(values[0]) || std::isnan(values[1]) ||
            out.readings.back().size() >= kF8MaxAircraft) {
          return;
        }
        F8Aircraft a = empty();
        copyId(id, a.id);
        for (const Meta& m : known) {
          if (m.id != id) continue;
          copyText(m.callsign, a.callsign, kF8CallSize);
          a.vehicle = isVehicle(m.source == "adsb_icao_nt" ? m.source : std::string(), m.category);
        }
        a.latitude = values[0] / 1e4;
        a.longitude = values[1] / 1e4;
        a.altitude = values[2];
        a.ground = values[2] == -1;
        a.speed = values[3];
        a.track = values[4];
        a.verticalRate = values[5];
        a.positionAge = values[6];
        out.readings.back().push_back(a);
      });
      out.missed.push_back(!read);
    });
  });
  return first.ok() && second.ok() && !out.readings.empty() && out.startMs > 0;
}

bool F8RouteList::lookup(const void* list, const char* callsign, F8Route& out) {
  for (const Entry& e : static_cast<const F8RouteList*>(list)->entries) {
    if (e.callsign == callsign) {
      out = e.route;
      return true;
    }
  }
  return false;
}

bool parseF8Routes(std::string_view text, F8RouteList& out) {
  out = F8RouteList();
  std::vector<std::pair<std::string, std::string>> towns;
  JsonReader r(text);
  r.object([&](std::string_view key) {
    if (key == "trasy") {
      r.object([&](std::string_view callsign) {
        F8RouteList::Entry e;
        e.callsign = std::string(callsign);
        int n = 0;
        r.array([&]() {
          std::string code;
          r.string(code);
          if (n < 2) copyText(code, n == 0 ? e.route.origin : e.route.destination, 5);
          ++n;
        });
        out.entries.push_back(e);
      });
    } else if (key == "miasta") {
      r.object([&](std::string_view code) {
        std::string name;
        const std::string kept(code);
        if (r.string(name)) towns.emplace_back(kept, name);
      });
    }
  });
  const auto town = [&towns](const char* code) {
    for (const auto& t : towns) {
      if (t.first == code) return t.second;
    }
    return std::string();
  };
  for (F8RouteList::Entry& e : out.entries) {
    f8CityName(e.route.origin, town(e.route.origin).c_str(), e.route.originCity);
    f8CityName(e.route.destination, town(e.route.destination).c_str(), e.route.destinationCity);
  }
  return r.ok() && !out.entries.empty();
}

void F8Playback::start(const F8Recording* recording) {
  recording_ = recording;
  f8Clear(traffic_);
  fed_ = -1;
}

void F8Playback::view(int64_t atMs, const F8RouteList& routes, F8View& out, int64_t& clockMs) {
  out.count = out.labelCount = 0;
  out.lastDataMs = -1;
  if (recording_ == nullptr || recording_->readings.empty()) return;
  const int64_t length = recording_->lengthMs();
  const int64_t at = ((atMs % length) + length) % length;
  const int index = static_cast<int>(at / recording_->stepMs);
  if (index < fed_) {  // pętla zaczęła się od nowa
    f8Clear(traffic_);
    fed_ = -1;
  }
  while (fed_ < index) {
    ++fed_;
    if (recording_->missed[static_cast<std::size_t>(fed_)]) continue;
    const std::vector<F8Aircraft>& rows = recording_->readings[static_cast<std::size_t>(fed_)];
    snapshot_.receivedMs = recording_->startMs + fed_ * recording_->stepMs;
    snapshot_.count = static_cast<int>(rows.size());
    for (std::size_t i = 0; i < rows.size(); ++i) snapshot_.aircraft[i] = rows[i];
    f8Add(traffic_, snapshot_);
  }
  clockMs = recording_->startMs + at;
  f8Evaluate(traffic_, clockMs, &F8RouteList::lookup, &routes, out);
}

void drawF8Recording(Canvas& frame, int64_t atMs, const BoardData& data, const F8Home& home, F8Playback& playback,
                     const F8RouteList& routes, F8Layers& layers) {
  static F8View view;  // za duży na stos tablicy
  F8Scene scene;
  playback.view(atMs, routes, view, scene.clockMs);
  scene.animMs = atMs;
  scene.part = f8DayPart(scene.clockMs);
  scene.weather = &data.weather;
  scene.denied = data.accessDenied;
  scene.home = home;
  scene.traffic = &view;
  drawF8(frame, scene, layers);
}

}  // namespace tablica
