#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <cctype>
#include <cstdint>
#include <pthread.h>
#include "utils.h"

using namespace std;

// ---------- types ----------
using CountMap = unordered_map<string, uint64_t>;

struct MapperArg {
    string filename;
    size_t start, end;
    CountMap *out_map;
};

struct ReducerArg {
    vector<CountMap> *maps; // pointer to vector of mapper maps
    vector<string> *keys;   // keys assigned to this reducer
    CountMap *out_map;      // where to write final counts for these keys
};

// ---------- helpers ----------
static inline bool is_word_char(char c) {
    return isalnum((unsigned char)c) || c == '\''; // allow apostrophes
}

// sanitize token: lowercase, remove leading/trailing non word chars
string normalize_token(const string &s) {
    string out;
    out.reserve(s.size());
    for (char c : s) {
        if (is_word_char(c)) out.push_back(tolower((unsigned char)c));
        else if (!out.empty()) break; // stop at first non-word after we've started
    }
    // trim leading/trailing non-word (already handled by condition), return
    return out;
}

// ---------- utils implementation (could be separate file) ----------

vector<Chunk> split_file_into_chunks(const string &filename, size_t m) {
    vector<Chunk> chunks;
    if (m == 0) return chunks;

    ifstream in(filename, ios::binary | ios::ate);
    if (!in) throw runtime_error("Failed to open file: " + filename);
    size_t filesize = in.tellg();
    if (filesize == 0) return chunks;

    size_t approx = filesize / m;
    size_t start = 0;

    for (size_t i = 0; i < m; ++i) {
        size_t chunk_start = start;
        size_t chunk_end = (i == m-1) ? filesize : chunk_start + approx;
        if (chunk_end > filesize) chunk_end = filesize;

        // adjust chunk_end forward until next whitespace to avoid splitting words
        if (chunk_end < filesize) {
            in.seekg(chunk_end);
            char c;
            while (in.get(c)) {
                if (isspace((unsigned char)c)) {
                    ++chunk_end; // include the whitespace
                    break;
                }
                ++chunk_end;
            }
            if (chunk_end > filesize) chunk_end = filesize;
        }

        chunks.push_back({chunk_start, chunk_end});
        start = chunk_end;
        if (start >= filesize) break;
    }

    // if fewer chunks due to small file, shrink
    return chunks;
}

string read_chunk(const string &filename, size_t start, size_t end) {
    if (end <= start) return string();
    size_t len = end - start;
    string s;
    s.resize(len);
    ifstream in(filename, ios::binary);
    if (!in) throw runtime_error("Failed to open file: " + filename);
    in.seekg(start);
    in.read(&s[0], len);
    return s;
}

// ---------- mapper ----------
void *mapper_thread(void *arg) {
    MapperArg *ma = reinterpret_cast<MapperArg*>(arg);
    string text = read_chunk(ma->filename, ma->start, ma->end);

    CountMap local;
    string token;
    token.reserve(32);

    for (size_t i = 0; i < text.size();) {
        // skip non-word
        while (i < text.size() && !is_word_char(text[i])) ++i;
        if (i >= text.size()) break;
        size_t j = i;
        while (j < text.size() && is_word_char(text[j])) ++j;
        token.assign(text.data() + i, j - i);
        string norm = normalize_token(token);
        if (!norm.empty()) local[norm]++;
        i = j;
    }

    *(ma->out_map) = std::move(local);
    return nullptr;
}

// ---------- reducer ----------
void *reducer_thread(void *arg) {
    ReducerArg *ra = reinterpret_cast<ReducerArg*>(arg);
    CountMap &out = *(ra->out_map);
    out.reserve(ra->keys->size()*2 + 10);

    for (const string &k : *(ra->keys)) {
        uint64_t sum = 0;
        for (const CountMap &m : *(ra->maps)) {
            auto it = m.find(k);
            if (it != m.end()) sum += it->second;
        }
        if (sum) out[k] = sum;
    }
    return nullptr;
}

// ---------- main ----------
int main(int argc, char **argv) {
    if (argc < 4) {
        cerr << "Usage: " << argv[0] << " <input-file> <num-mappers> <num-reducers>\n";
        return 1;
    }
    string filename = argv[1];
    size_t M = stoul(argv[2]);
    size_t R = stoul(argv[3]);
    if (M == 0) M = 1;
    if (R == 0) R = 1;

    // 1) Split file
    vector<Chunk> chunks = split_file_into_chunks(filename, M);
    if (chunks.empty()) {
        cerr << "No chunks produced; empty file?\n";
        return 1;
    }

    // If we produced fewer chunks than requested, adjust M
    M = chunks.size();

    // 2) Launch mappers
    vector<pthread_t> mthreads(M);
    vector<CountMap> mapper_maps(M);
    vector<MapperArg> marg(M);

    for (size_t i = 0; i < M; ++i) {
        marg[i].filename = filename;
        marg[i].start = chunks[i].start;
        marg[i].end = chunks[i].end;
        marg[i].out_map = &mapper_maps[i];
        int rc = pthread_create(&mthreads[i], nullptr, mapper_thread, &marg[i]);
        if (rc) {
            cerr << "Failed to create mapper thread " << i << " rc=" << rc << "\n";
            return 1;
        }
    }

    for (size_t i = 0; i < M; ++i) pthread_join(mthreads[i], nullptr);

    // 3) Prepare keys and partition to reducers
    unordered_set<string> all_keys;
    all_keys.reserve(10000);
    for (const auto &mp : mapper_maps) {
        for (const auto &p : mp) all_keys.insert(p.first);
    }

    vector<string> keys_vec;
    keys_vec.reserve(all_keys.size());
    for (const auto &k : all_keys) keys_vec.push_back(k);

    // Partition keys by hashing
    vector<vector<string>> reducer_keys(R);
    for (size_t i = 0; i < keys_vec.size(); ++i) {
        size_t bucket = std::hash<string>{}(keys_vec[i]) % R;
        reducer_keys[bucket].push_back(keys_vec[i]);
    }

    // 4) Launch reducers
    vector<pthread_t> rthreads(R);
    vector<CountMap> reducer_maps(R);
    vector<ReducerArg> rarg(R);

    for (size_t i = 0; i < R; ++i) {
        rarg[i].maps = &mapper_maps;
        rarg[i].keys = &reducer_keys[i];
        rarg[i].out_map = &reducer_maps[i];
        int rc = pthread_create(&rthreads[i], nullptr, reducer_thread, &rarg[i]);
        if (rc) {
            cerr << "Failed to create reducer thread " << i << " rc=" << rc << "\n";
            return 1;
        }
    }

    for (size_t i = 0; i < R; ++i) pthread_join(rthreads[i], nullptr);

    // 5) Merge reducer_maps into final
    CountMap final_map;
    for (const auto &rm : reducer_maps) {
        for (const auto &p : rm) final_map[p.first] += p.second;
    }

    // 6) Output sorted by frequency desc
    vector<pair<string, uint64_t>> items;
    items.reserve(final_map.size());
    for (auto &p : final_map) items.emplace_back(p.first, p.second);
    sort(items.begin(), items.end(), [](auto &a, auto &b){
        if (a.second != b.second) return a.second > b.second;
        return a.first < b.first;
    });

    size_t to_show = min<size_t>(items.size(), 50);
    for (size_t i = 0; i < to_show; ++i) {
        cout << items[i].first << "\t" << items[i].second << "\n";
    }

    return 0;
}