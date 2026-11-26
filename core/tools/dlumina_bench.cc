// dlumina-bench — batch optimizer and metric tool for tuning the Diet Lumina engine.
//
//   dlumina-bench optimize [--level 0|1|2] [--target S] [--maxd D] [--full]
//                          [--strip-gps|--strip-all] [--resize-long PX] [--force]
//                          [--csv FILE] --out DIR <files or dirs...>
//   dlumina-bench compare <a> <b>      # SSIMULACRA2 of b vs a
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "dlumina/dlumina.h"

namespace fs = std::filesystem;

static bool ReadFile(const fs::path& p, std::vector<uint8_t>* out) {
  std::ifstream f(p, std::ios::binary);
  if (!f) return false;
  out->assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
  return true;
}

static bool WriteFile(const fs::path& p, const uint8_t* d, size_t n) {
  std::ofstream f(p, std::ios::binary);
  if (!f) return false;
  f.write(reinterpret_cast<const char*>(d), std::streamsize(n));
  return bool(f);
}

static bool IsImage(const fs::path& p) {
  std::string e = p.extension().string();
  for (char& c : e) c = char(std::tolower(static_cast<unsigned char>(c)));
  return e == ".jpg" || e == ".jpeg" || e == ".heic" || e == ".heif" || e == ".hif";
}

// Minimal binary PPM (P6, maxval 255) reader for metric validation.
static bool ReadPpm(const char* path, uint32_t* w, uint32_t* h, std::vector<uint8_t>* px) {
  std::vector<uint8_t> d;
  if (!ReadFile(path, &d) || d.size() < 2 || d[0] != 'P' || d[1] != '6') return false;
  size_t i = 2;
  long vals[3];
  for (long& v : vals) {
    while (i < d.size() && (std::isspace(d[i]) || d[i] == '#')) {
      if (d[i] == '#') while (i < d.size() && d[i] != '\n') ++i;
      else ++i;
    }
    v = 0;
    while (i < d.size() && std::isdigit(d[i])) v = v * 10 + (d[i++] - '0');
  }
  ++i;
  *w = uint32_t(vals[0]);
  *h = uint32_t(vals[1]);
  if (vals[2] != 255 || d.size() < i + size_t(*w) * *h * 3) return false;
  px->assign(d.begin() + long(i), d.begin() + long(i + size_t(*w) * *h * 3));
  return true;
}

static int ComparePpm(const char* a, const char* b) {
  uint32_t w1, h1, w2, h2;
  std::vector<uint8_t> pa, pb;
  if (!ReadPpm(a, &w1, &h1, &pa) || !ReadPpm(b, &w2, &h2, &pb) || w1 != w2 || h1 != h2) {
    std::fprintf(stderr, "bad PPM input\n");
    return 2;
  }
  double s = 0;
  if (dl_compare_rgb8(w1, h1, pa.data(), pb.data(), &s) != DL_OK) return 2;
  std::printf("%.4f\n", s);
  return 0;
}

static int Compare(const char* a, const char* b) {
  std::vector<uint8_t> da, db;
  if (!ReadFile(a, &da) || !ReadFile(b, &db)) {
    std::fprintf(stderr, "cannot read input\n");
    return 2;
  }
  double s = 0;
  const int st = dl_compare(da.data(), da.size(), db.data(), db.size(), &s);
  if (st != DL_OK) {
    std::fprintf(stderr, "compare failed (%d)\n", st);
    return 2;
  }
  std::printf("%.4f\n", s);
  return 0;
}

int main(int argc, char** argv) {
  if (argc >= 4 && std::strcmp(argv[1], "compare") == 0) return Compare(argv[2], argv[3]);
  if (argc >= 4 && std::strcmp(argv[1], "compare-ppm") == 0) return ComparePpm(argv[2], argv[3]);
  if (argc < 2 || std::strcmp(argv[1], "optimize") != 0) {
    std::fprintf(stderr, "usage: dlumina-bench optimize|compare ...  (engine %s)\n", dl_version());
    return 2;
  }
  dl_options o;
  dl_options_default(&o);
  o.skip_low_quality = 0;
  o.min_saving = 0.0f;
  std::string out_dir, csv_path;
  std::vector<fs::path> inputs;
  for (int i = 2; i < argc; ++i) {
    const std::string a = argv[i];
    auto next = [&]() -> const char* { return i + 1 < argc ? argv[++i] : ""; };
    if (a == "--level") o.level = std::atoi(next());
    else if (a == "--target") o.target_score = float(std::atof(next()));
    else if (a == "--maxd") o.max_distance = float(std::atof(next()));
    else if (a == "--full") o.full_metric = 1;
    else if (a == "--strip-gps") o.metadata = DL_META_STRIP_GPS;
    else if (a == "--strip-all") o.metadata = DL_META_STRIP_ALL;
    else if (a == "--resize-long") { o.resize_mode = DL_RESIZE_LONG_EDGE; o.resize_a = uint32_t(std::atoi(next())); }
    else if (a == "--force") o.force = 1;
    else if (a == "--out") out_dir = next();
    else if (a == "--csv") csv_path = next();
    else inputs.emplace_back(a);
  }
  if (out_dir.empty() || inputs.empty()) {
    std::fprintf(stderr, "missing --out or inputs\n");
    return 2;
  }
  fs::create_directories(out_dir);
  std::vector<fs::path> files;
  for (const auto& p : inputs) {
    if (fs::is_directory(p)) {
      for (const auto& e : fs::directory_iterator(p)) {
        if (e.is_regular_file() && IsImage(e.path())) files.push_back(e.path());
      }
    } else {
      files.push_back(p);
    }
  }
  std::sort(files.begin(), files.end());

  FILE* csv = csv_path.empty() ? nullptr : std::fopen(csv_path.c_str(), "w");
  if (csv) {
    std::fprintf(csv, "file,status,skip,in_bytes,out_bytes,saving_pct,distance,score,"
                      "in_quality,iterations,ms_decode,ms_search,ms_encode,ms_total\n");
  }
  dl_engine* eng = dl_engine_new();
  uint64_t tin = 0, tout = 0;
  double tms = 0;
  for (const auto& f : files) {
    std::vector<uint8_t> data;
    if (!ReadFile(f, &data)) continue;
    dl_result r;
    std::memset(&r, 0, sizeof(r));
    r.struct_size = sizeof(r);
    uint8_t* out = nullptr;
    size_t out_len = 0;
    const int st = dl_optimize(eng, data.data(), data.size(), &o, &out, &out_len, &r, nullptr);
    uint64_t ob = data.size();
    if (st == DL_OK) {
      fs::path dst = fs::path(out_dir) / f.filename();
      dst.replace_extension(".jpg");
      WriteFile(dst, out, out_len);
      ob = out_len;
      dl_free_buffer(out);
    }
    tin += data.size();
    tout += ob;
    tms += r.ms_total;
    const double saving = 100.0 * (1.0 - double(ob) / double(data.size()));
    std::printf("%-40s st=%2d skip=%d %9zu -> %9llu (%5.1f%%) d=%.2f s=%.2f q=%d it=%u %.0fms %s\n",
                f.filename().string().c_str(), st, r.skip_reason, data.size(),
                (unsigned long long)ob, saving, r.distance, r.score, r.estimated_input_quality,
                r.iterations, r.ms_total, r.message);
    if (csv) {
      std::fprintf(csv, "%s,%d,%d,%zu,%llu,%.2f,%.3f,%.3f,%d,%u,%.1f,%.1f,%.1f,%.1f\n",
                   f.filename().string().c_str(), st, r.skip_reason, data.size(),
                   (unsigned long long)ob, saving, r.distance, r.score,
                   r.estimated_input_quality, r.iterations, r.ms_decode, r.ms_search,
                   r.ms_encode, r.ms_total);
    }
  }
  dl_engine_free(eng);
  if (csv) std::fclose(csv);
  if (tin) {
    std::printf("TOTAL %zu files: %llu -> %llu bytes, saving %.1f%%, %.0f ms total\n", files.size(),
                (unsigned long long)tin, (unsigned long long)tout,
                100.0 * (1.0 - double(tout) / double(tin)), tms);
  }
  return 0;
}
