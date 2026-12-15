/*
 * Copyright 2026 Sukanle(https://github.com/Sukanle)
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

export module skl.epcd.test.support:bench;

import std.compat;
export import mcpplibs.mtest.bench;

export namespace skl::epcd::test::bench {

using Benchmark = struct Registrar;

class State {
public:
    struct iterator {
        int value;

        int operator*() const { return value; }
        iterator &operator++() {
            ++value;
            return *this;
        }
        bool operator!=(const iterator &other) const { return value != other.value; }
    };

    explicit State(std::span<const std::int64_t> args = {})
        : arguments(args.begin(), args.end()) {}

    iterator begin() const { return {0}; }
    iterator end() const { return {1}; }

    [[nodiscard]] std::int64_t range(int index) const {
        return index >= 0 && static_cast<std::size_t>(index) < arguments.size() ? arguments[index] : 0;
    }

    [[nodiscard]] std::int64_t iterations() const { return 1; }
    [[nodiscard]] int thread_index() const { return 0; }
    [[nodiscard]] int threads() const { return 1; }

    void PauseTiming() {}
    void ResumeTiming() {}
    void SetItemsProcessed(std::int64_t) {}
    void SetBytesProcessed(std::int64_t) {}

    void SkipWithError(std::string_view message) {
        error = true;
        error_message = message;
    }

    std::map<std::string, double> counters;
    bool error = false;
    std::string error_message;

private:
    std::vector<std::int64_t> arguments;
};

template<typename T>
void DoNotOptimize(const T &value) {
    mcpplibs::mtest::bench::keep(value);
}

inline void ClobberMemory() {
#if defined(_MSC_VER)
    _ReadWriteBarrier();
#else
    asm volatile("" ::: "memory");
#endif
}

using Function = std::function<void(State &)>;

struct Registrar {
    Registrar(std::string name, Function function)
        : name(std::move(name))
        , function(std::move(function)) {}

    Registrar *operator->() { return this; }

    Registrar *Arg(std::int64_t value) {
        arguments.push_back(value);
        return this;
    }

    Registrar *Args(std::initializer_list<std::int64_t> values) {
        argument_sets.emplace_back(values);
        return this;
    }

    Registrar *Range(std::int64_t, std::int64_t) { return this; }

    Registrar *Threads(int value) {
        thread_counts.push_back(value);
        return this;
    }

    Registrar *Name(std::string value) {
        name = std::move(value);
        return this;
    }

    Registrar *Unit(std::int64_t) { return this; }
    Registrar *Iterations(std::int64_t) { return this; }
    Registrar *UseRealTime() { return this; }
    Registrar *Repetitions(std::int64_t) { return this; }
    Registrar *DisplayAggregatesOnly(bool) { return this; }
    Registrar *ArgName(std::string_view) { return this; }
    Registrar *ArgNames(std::initializer_list<std::string_view>) { return this; }

    template<typename F>
    Registrar *Apply(F &&configure) {
        configure(this);
        return this;
    }

    std::string name;
    Function function;
    std::vector<std::int64_t> arguments;
    std::vector<std::vector<std::int64_t>> argument_sets;
    std::vector<int> thread_counts;
};

inline std::vector<Registrar *> &registry() {
    static std::vector<Registrar *> entries;
    return entries;
}

inline Registrar *add(std::string_view name, Function function) {
    auto *entry = new Registrar(std::string(name), std::move(function));
    registry().push_back(entry);
    return entry;
}

inline Registrar *RegisterBenchmark(std::string_view name, Function function) { return add(name, std::move(function)); }

void run_all();

inline void Initialize(int *, char **) {}
inline bool ReportUnrecognizedArguments(int, char **) { return false; }
inline void RunSpecifiedBenchmarks() { run_all(); }
inline void Shutdown() {}

}   // namespace skl::epcd::test::bench

export namespace skl::epcd::test::bench {

void run_all() {
    for (Registrar *entry : registry()) {
        std::vector<std::vector<std::int64_t>> argument_sets = entry->argument_sets;
        if (argument_sets.empty()) {
            if (entry->arguments.empty()) {
                argument_sets.push_back({});
            } else if (entry->arguments.size() == 1) {
                for (auto value : entry->arguments)
                    argument_sets.push_back({value});
            } else {
                argument_sets.push_back(entry->arguments);
            }
        }

        for (const auto &arguments : argument_sets) {
            std::string name = entry->name;
            if (!arguments.empty()) {
                name += "/";
                for (std::size_t i = 0; i < arguments.size(); ++i) {
                    if (i != 0) name += ",";
                    name += std::to_string(arguments[i]);
                }
            }

            mcpplibs::mtest::bench::measure(name, [&] {
                State state(arguments);
                entry->function(state);
                if (state.error) mcpplibs::mtest::skip(state.error_message);
            });
        }
    }
}

}   // namespace skl::epcd::test::bench
