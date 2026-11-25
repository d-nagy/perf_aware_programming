/// This is a personal attempt to investigate the performance of different
/// looping techniques in C for calculating a sum.
///
/// As I continue the course I will learn how to time code like this better.

#include <assert.h>
#include <immintrin.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define MAX_INPUT_SIZE 262144
#define DEFAULT_INPUT_SIZE 4096
#define DEFAULT_CALLS 10000000

typedef int i32;
typedef unsigned int u32;
typedef long i64;
typedef float f32;
typedef double f64;

u32 single_scalar(u32 count, u32 *input) {
  u32 sum = 0;
  for (u32 idx = 0; idx < count; idx++) {
    sum += input[idx];
  }
  return sum;
}

u32 unroll_2_scalar(u32 count, u32 *input) {
  u32 sum = 0;
  for (u32 idx = 0; idx < count; idx += 2) {
    sum += input[idx];
    sum += input[idx + 1];
  }
  return sum;
}

u32 unroll_4_scalar(u32 count, u32 *input) {
  u32 sum = 0;
  for (u32 idx = 0; idx < count; idx += 4) {
    sum += input[idx];
    sum += input[idx + 1];
    sum += input[idx + 2];
    sum += input[idx + 3];
  }
  return sum;
}

u32 unroll_8_scalar(u32 count, u32 *input) {
  u32 sum = 0;
  for (u32 idx = 0; idx < count; idx += 8) {
    sum += input[idx];
    sum += input[idx + 1];
    sum += input[idx + 2];
    sum += input[idx + 3];
    sum += input[idx + 4];
    sum += input[idx + 5];
    sum += input[idx + 6];
    sum += input[idx + 7];
  }
  return sum;
}

u32 dual_scalar(u32 count, u32 *input) {
  u32 sum_a = 0;
  u32 sum_b = 0;
  for (u32 idx = 0; idx < count; idx += 2) {
    sum_a += input[idx];
    sum_b += input[idx + 1];
  }
  return sum_a + sum_b;
}

u32 quad_scalar(u32 count, u32 *input) {
  u32 sum_a = 0;
  u32 sum_b = 0;
  u32 sum_c = 0;
  u32 sum_d = 0;
  for (u32 idx = 0; idx < count; idx += 4) {
    sum_a += input[idx];
    sum_b += input[idx + 1];
    sum_c += input[idx + 2];
    sum_d += input[idx + 3];
  }
  return sum_a + sum_b + sum_c + sum_d;
}

u32 quad_scalar_ptr(u32 count, u32 *input) {
  u32 sum_a = 0;
  u32 sum_b = 0;
  u32 sum_c = 0;
  u32 sum_d = 0;

  count /= 4;
  while (count--) {
    sum_a += *input;
    sum_b += *(input + 1);
    sum_c += *(input + 2);
    sum_d += *(input + 3);
    input += 4;
  }
  return sum_a + sum_b + sum_c + sum_d;
}

__attribute__((target("ssse3"))) u32 single_sse(u32 count, u32 *input) {
  __m128i sum = _mm_setzero_si128();
  for (u32 idx = 0; idx < count; idx += 4) {
    sum = _mm_add_epi32(sum, _mm_load_si128((__m128i *)&input[idx]));
  }

  // this will make the top 2 lanes of sum equal to the bottom two lanes
  sum = _mm_hadd_epi32(sum, sum);

  // this will result in every lane containing the final result value
  sum = _mm_hadd_epi32(sum, sum);

  // take only one lane
  return _mm_cvtsi128_si32(sum);
}

__attribute__((target("avx2"))) u32 single_avx(u32 count, u32 *input) {
  __m256i sum = _mm256_setzero_si256();
  for (u32 idx = 0; idx < count; idx += 8) {
    // not sure yet why we need loadu now when for sse we could use load
    // loadu is for unaligned addresses, while load is for aligned addresses
    sum = _mm256_add_epi32(sum, _mm256_loadu_si256((__m256i *)&input[idx]));
  }

  sum = _mm256_hadd_epi32(sum, sum);
  sum = _mm256_hadd_epi32(sum, sum);
  // some horrific lane segregation stuff needs to be handled here
  __m256i sum_s = _mm256_permute2x128_si256(sum, sum, 1 | (1 << 4));
  sum = _mm256_hadd_epi32(sum, sum_s);

  // take only one lane
  return _mm256_cvtsi256_si32(sum);
}

__attribute__((target("avx2"))) u32 dual_avx(u32 count, u32 *input) {
  __m256i sum_a = _mm256_setzero_si256();
  __m256i sum_b = _mm256_setzero_si256();

  for (u32 idx = 0; idx < count; idx += 16) {
    sum_a = _mm256_add_epi32(sum_a, _mm256_loadu_si256((__m256i *)&input[idx]));
    sum_b =
        _mm256_add_epi32(sum_b, _mm256_loadu_si256((__m256i *)&input[idx + 8]));
  }

  __m256i sum = _mm256_hadd_epi32(sum_a, sum_b);

  sum = _mm256_hadd_epi32(sum, sum);
  sum = _mm256_hadd_epi32(sum, sum);
  __m256i sum_s = _mm256_permute2x128_si256(sum, sum, 1 | (1 << 4));
  sum = _mm256_hadd_epi32(sum, sum_s);

  return _mm256_cvtsi256_si32(sum);
}

__attribute__((target("avx2"))) u32 quad_avx(u32 count, u32 *input) {
  __m256i sum_a = _mm256_setzero_si256();
  __m256i sum_b = _mm256_setzero_si256();
  __m256i sum_c = _mm256_setzero_si256();
  __m256i sum_d = _mm256_setzero_si256();

  for (u32 idx = 0; idx < count; idx += 32) {
    sum_a = _mm256_add_epi32(sum_a, _mm256_loadu_si256((__m256i *)&input[idx]));
    sum_b =
        _mm256_add_epi32(sum_b, _mm256_loadu_si256((__m256i *)&input[idx + 8]));
    sum_c = _mm256_add_epi32(sum_a,
                             _mm256_loadu_si256((__m256i *)&input[idx + 16]));
    sum_d = _mm256_add_epi32(sum_b,
                             _mm256_loadu_si256((__m256i *)&input[idx + 24]));
  }

  __m256i sum_ab = _mm256_hadd_epi32(sum_a, sum_b);
  __m256i sum_cd = _mm256_hadd_epi32(sum_c, sum_d);
  __m256i sum = _mm256_hadd_epi32(sum_ab, sum_cd);

  sum = _mm256_hadd_epi32(sum, sum);
  sum = _mm256_hadd_epi32(sum, sum);
  __m256i sum_s = _mm256_permute2x128_si256(sum, sum, 1 | (1 << 4));
  sum = _mm256_hadd_epi32(sum, sum_s);

  return _mm256_cvtsi256_si32(sum);
}

__attribute__((target("avx2"))) u32 quad_avx_ptr(u32 count, u32 *input) {
  __m256i sum_a = _mm256_setzero_si256();
  __m256i sum_b = _mm256_setzero_si256();
  __m256i sum_c = _mm256_setzero_si256();
  __m256i sum_d = _mm256_setzero_si256();

  count /= 32;
  while (count--) {
    sum_a = _mm256_add_epi32(sum_a, _mm256_loadu_si256((__m256i *)&input[0]));
    sum_b = _mm256_add_epi32(sum_b, _mm256_loadu_si256((__m256i *)&input[8]));
    sum_c = _mm256_add_epi32(sum_a, _mm256_loadu_si256((__m256i *)&input[16]));
    sum_d = _mm256_add_epi32(sum_b, _mm256_loadu_si256((__m256i *)&input[24]));

    input += 32;
  }

  __m256i sum_ab = _mm256_hadd_epi32(sum_a, sum_b);
  __m256i sum_cd = _mm256_hadd_epi32(sum_c, sum_d);
  __m256i sum = _mm256_hadd_epi32(sum_ab, sum_cd);

  sum = _mm256_hadd_epi32(sum, sum);
  sum = _mm256_hadd_epi32(sum, sum);
  __m256i sum_s = _mm256_permute2x128_si256(sum, sum, 1 | (1 << 4));
  sum = _mm256_hadd_epi32(sum, sum_s);

  return _mm256_cvtsi256_si32(sum);
}

void timedelta(struct timespec *ts_start, struct timespec *ts_end,
               struct timespec *ts_delta) {
  assert(ts_start->tv_sec <= ts_end->tv_sec);

  i64 sec_delta = ts_end->tv_sec - ts_start->tv_sec;
  i64 nsec_delta = ts_end->tv_nsec - ts_start->tv_nsec;

  if (nsec_delta > 0) {
    ts_delta->tv_sec = sec_delta;
    ts_delta->tv_nsec = nsec_delta;
  } else {
    // lets say we had 4.2 - 2.8 -> 1.4:
    // sec_delta = 2
    // nsec_delta = 2e9 - 8e9 = -6e9
    // need to do sec_delta-- and nsec_delta = 1e10 + nsec_delta
    ts_delta->tv_sec = sec_delta - 1;
    ts_delta->tv_nsec = 1000000000 + nsec_delta;
  }
}

typedef u32 (*add_loop_func)(u32, u32 *);
void timeit(add_loop_func fp, u32 count, u32 *input, u32 repeats,
            struct timespec *ts_delta) {
  struct timespec ts_start, ts_end;

  clock_gettime(CLOCK_MONOTONIC, &ts_start);
  while (repeats--) {
    [[clang::noinline]] fp(count, input);
  }
  clock_gettime(CLOCK_MONOTONIC, &ts_end);

  timedelta(&ts_start, &ts_end, ts_delta);
}

[[clang::optnone]] int main(int arg_count, char **args) {
  char *func_name = "single_scalar";
  i32 calls = DEFAULT_CALLS;
  i32 input_size = DEFAULT_INPUT_SIZE;

  if (arg_count >= 2) {
    func_name = args[1];
    if (arg_count >= 3) {
      input_size = atoi(args[2]);
      if (arg_count >= 4) {
        calls = atoi(args[3]);
      }
    }
  }

  struct timespec ts_delta;
  add_loop_func fp;

  if (strcmp(func_name, "single_scalar") == 0) {
    fp = &single_scalar;
  } else if (strcmp(func_name, "unroll_2_scalar") == 0) {
    fp = &unroll_2_scalar;
  } else if (strcmp(func_name, "unroll_4_scalar") == 0) {
    fp = &unroll_4_scalar;
  } else if (strcmp(func_name, "unroll_8_scalar") == 0) {
    fp = &unroll_8_scalar;
  } else if (strcmp(func_name, "dual_scalar") == 0) {
    fp = &dual_scalar;
  } else if (strcmp(func_name, "quad_scalar") == 0) {
    fp = &quad_scalar;
  } else if (strcmp(func_name, "quad_scalar_ptr") == 0) {
    fp = &quad_scalar_ptr;
  } else if (strcmp(func_name, "single_sse") == 0) {
    fp = &single_sse;
  } else if (strcmp(func_name, "single_avx") == 0) {
    fp = &single_avx;
  } else if (strcmp(func_name, "dual_avx") == 0) {
    fp = &dual_avx;
  } else if (strcmp(func_name, "quad_avx") == 0) {
    fp = &quad_avx;
  } else if (strcmp(func_name, "quad_avx_ptr") == 0) {
    fp = &quad_avx_ptr;
  } else {
    printf("error: no function called '%s'\n", func_name);
    return 1;
  }

  u32 input[MAX_INPUT_SIZE];
  u32 zero_count = MAX_INPUT_SIZE;
  u32 nonzero_count = input_size;
  while (zero_count-- > nonzero_count) {
    input[zero_count] = 0;
  }
  while (nonzero_count--) {
    input[nonzero_count] = nonzero_count;
  }

  printf("%s (%d), %d calls\n", func_name, input_size, calls);

  timeit(fp, input_size, input, calls, &ts_delta);

  i64 elapsed_ns = ts_delta.tv_sec * 1000000000 + ts_delta.tv_nsec;
  f64 elapsed_s = (f64)elapsed_ns / 1000000000.0;
  f64 ns_per_call = (f64)elapsed_ns / calls;

  printf("================================================================\n");
  printf("Seconds for %d calls: %.9lf\n", calls, elapsed_s);
  printf("Avg. ns/call: %.9lf\n", ns_per_call);
  printf("Avg. adds/ns: %.9lf\n", (f64)input_size / ns_per_call);
  printf("================================================================\n");

  return 0;
}
