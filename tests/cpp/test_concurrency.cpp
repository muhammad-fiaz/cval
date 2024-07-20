#include <cval/cval.hpp>

#include "test_harness.h"

#include <atomic>
#include <string>
#include <thread>
#include <vector>

static cval::schema make_shared_schema() {
    cval::schema name(CVAL_SCHEMA_STRING);
    name.string_min_length(2).string_max_length(32);
    cval::schema scores(CVAL_SCHEMA_ARRAY);
    cval::schema score(CVAL_SCHEMA_INT);
    score.int_range(0, 100);
    scores.array_set_items(score).array_min_items(1).array_max_items(4);
    cval::schema person(CVAL_SCHEMA_OBJECT);
    person.object_add_field("name", name, true)
        .object_add_field("scores", scores, true)
        .object_unknown_fields(CVAL_UNKNOWN_FIELD_REJECT)
        .finalize();
    return person;
}

static void test_concurrent_validation_on_shared_schema() {
    cval::schema person = make_shared_schema();
    CHECK(person.finalized());

    constexpr int thread_count = 8;
    constexpr int iterations = 400;
    std::atomic<int> failures{0};
    std::vector<std::thread> threads;
    threads.reserve(thread_count);

    for (int t = 0; t < thread_count; ++t) {
        threads.emplace_back([&person, &failures, t]() {
            for (int i = 0; i < iterations; ++i) {
                const bool want_valid = ((t + i) % 2) == 0;
                cval_value_t name_value =
                    cval::make_string(want_valid ? "Ada Lovelace" : "A");
                int first_score = want_valid ? 90 : 150;
                cval_value_t score_items[2] = {cval::make_int(first_score),
                                               cval::make_int(70)};
                cval_value_t scores = cval::make_array(score_items, 2);
                cval_field_t fields[2] = {
                    cval_field_make(cval_string_view_cstr("name"), &name_value),
                    cval_field_make(cval_string_view_cstr("scores"), &scores),
                };
                cval_value_t value = cval::make_object(fields, 2);

                cval::result outcome = person.validate(value);
                if (outcome.status() != CVAL_STATUS_OK) {
                    failures.fetch_add(1, std::memory_order_relaxed);
                    continue;
                }
                if (want_valid) {
                    if (!outcome.valid() || outcome.error_count() != 0) {
                        failures.fetch_add(1, std::memory_order_relaxed);
                    }
                    continue;
                }
                if (outcome.valid() || outcome.error_count() != 2) {
                    failures.fetch_add(1, std::memory_order_relaxed);
                    continue;
                }
                const cval_error_t *first = outcome.error(0);
                const cval_error_t *second = outcome.error(1);
                if (first == nullptr || second == nullptr ||
                    first->code != CVAL_ERROR_STRING_TOO_SHORT ||
                    second->code != CVAL_ERROR_INT_TOO_LARGE ||
                    std::string(first->path) != "name" ||
                    std::string(second->path) != "scores[0]") {
                    failures.fetch_add(1, std::memory_order_relaxed);
                }
            }
        });
    }
    for (std::thread &thread : threads) {
        thread.join();
    }
    CHECK_INT(failures.load(), 0);
}

static void test_shared_schema_reference_counting() {
    cval::schema base = make_shared_schema();
    cval_schema_t *raw = base.native();
    cval_schema_t *retained = cval_schema_retain(raw);
    CHECK(retained == raw);
    cval_schema_t *second = cval_schema_retain(raw);
    CHECK(second == raw);
    cval_schema_destroy(retained);
    cval_schema_destroy(second);

    cval_value_t name_value = cval::make_string("Grace");
    cval_value_t score_items[1] = {cval::make_int(50)};
    cval_value_t scores = cval::make_array(score_items, 1);
    cval_field_t fields[2] = {
        cval_field_make(cval_string_view_cstr("name"), &name_value),
        cval_field_make(cval_string_view_cstr("scores"), &scores),
    };
    cval_value_t value = cval::make_object(fields, 2);
    CHECK(base.validate(value).valid());
}

int main() {
    RUN_TEST(test_concurrent_validation_on_shared_schema);
    RUN_TEST(test_shared_schema_reference_counting);
    return TEST_SUMMARY();
}
