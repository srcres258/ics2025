#include <fixedptc.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int tests = 0, failures = 0;

#define CHECK(cond, msg) do { \
	tests++; \
	if (!(cond)) { \
		failures++; \
		printf("FAIL [%d]: %s\n", tests, msg); \
	} else { \
		printf("OK   [%d]: %s\n", tests, msg); \
	} \
} while(0)

static void test_floor(void) {
	CHECK(fixedpt_floor(fixedpt_rconst(1.5)) == fixedpt_rconst(1.0),
	      "floor(1.5) == 1.0");

	CHECK(fixedpt_floor(fixedpt_rconst(-1.5)) == fixedpt_rconst(-2.0),
	      "floor(-1.5) == -2.0");

	CHECK(fixedpt_floor(fixedpt_rconst(3.0)) == fixedpt_rconst(3.0),
	      "floor(3.0) == 3.0");

	CHECK(fixedpt_floor(fixedpt_rconst(-3.0)) == fixedpt_rconst(-3.0),
	      "floor(-3.0) == -3.0");

	CHECK(fixedpt_floor(fixedpt_rconst(0.5)) == fixedpt_rconst(0.0),
	      "floor(0.5) == 0.0");

	CHECK(fixedpt_floor(fixedpt_rconst(-0.5)) == fixedpt_rconst(-1.0),
	      "floor(-0.5) == -1.0");

	CHECK(fixedpt_floor(0) == 0,
	      "floor(0.0) == 0.0");

	CHECK(fixedpt_floor(FIXEDPT_ONE) == FIXEDPT_ONE,
	      "floor(1.0) == 1.0");

	CHECK(fixedpt_floor(-FIXEDPT_ONE) == -FIXEDPT_ONE,
	      "floor(-1.0) == -1.0");
}

static void test_ceil(void) {
	CHECK(fixedpt_ceil(fixedpt_rconst(1.5)) == fixedpt_rconst(2.0),
	      "ceil(1.5) == 2.0");

	CHECK(fixedpt_ceil(fixedpt_rconst(-1.5)) == fixedpt_rconst(-1.0),
	      "ceil(-1.5) == -1.0");

	CHECK(fixedpt_ceil(fixedpt_rconst(3.0)) == fixedpt_rconst(3.0),
	      "ceil(3.0) == 3.0");

	CHECK(fixedpt_ceil(fixedpt_rconst(-3.0)) == fixedpt_rconst(-3.0),
	      "ceil(-3.0) == -3.0");

	CHECK(fixedpt_ceil(fixedpt_rconst(0.5)) == fixedpt_rconst(1.0),
	      "ceil(0.5) == 1.0");

	CHECK(fixedpt_ceil(fixedpt_rconst(-0.5)) == 0,
	      "ceil(-0.5) == 0.0");

	CHECK(fixedpt_ceil(0) == 0,
	      "ceil(0.0) == 0.0");

	CHECK(fixedpt_ceil(FIXEDPT_ONE) == FIXEDPT_ONE,
	      "ceil(1.0) == 1.0");

	CHECK(fixedpt_ceil(-FIXEDPT_ONE) == -FIXEDPT_ONE,
	      "ceil(-1.0) == -1.0");
}

static void test_mul(void) {
	CHECK(fixedpt_mul(fixedpt_rconst(2.0), fixedpt_rconst(3.0)) == fixedpt_rconst(6.0),
	      "mul(2.0, 3.0) == 6.0");

	CHECK(fixedpt_mul(fixedpt_rconst(-2.0), fixedpt_rconst(3.0)) == fixedpt_rconst(-6.0),
	      "mul(-2.0, 3.0) == -6.0");

	CHECK(fixedpt_mul(fixedpt_rconst(-2.0), fixedpt_rconst(-3.0)) == fixedpt_rconst(6.0),
	      "mul(-2.0, -3.0) == 6.0");

	CHECK(fixedpt_mul(fixedpt_rconst(1.5), fixedpt_rconst(2.0)) == fixedpt_rconst(3.0),
	      "mul(1.5, 2.0) == 3.0");

	CHECK(fixedpt_mul(FIXEDPT_ONE, FIXEDPT_ONE) == FIXEDPT_ONE,
	      "mul(1.0, 1.0) == 1.0");

	CHECK(fixedpt_mul(0, fixedpt_rconst(5.0)) == 0,
	      "mul(0.0, 5.0) == 0.0");
}

static void test_div(void) {
	CHECK(fixedpt_div(fixedpt_rconst(6.0), fixedpt_rconst(2.0)) == fixedpt_rconst(3.0),
	      "div(6.0, 2.0) == 3.0");

	CHECK(fixedpt_div(fixedpt_rconst(-6.0), fixedpt_rconst(2.0)) == fixedpt_rconst(-3.0),
	      "div(-6.0, 2.0) == -3.0");

	CHECK(fixedpt_div(FIXEDPT_ONE, FIXEDPT_ONE) == FIXEDPT_ONE,
	      "div(1.0, 1.0) == 1.0");

	CHECK(fixedpt_div(fixedpt_rconst(5.0), fixedpt_rconst(2.0)) == fixedpt_rconst(2.5),
	      "div(5.0, 2.0) == 2.5");

	CHECK(fixedpt_div(fixedpt_rconst(-5.0), fixedpt_rconst(2.0)) == fixedpt_rconst(-2.5),
	      "div(-5.0, 2.0) == -2.5");
}

static void test_abs(void) {
	CHECK(fixedpt_abs(fixedpt_rconst(-5.0)) == fixedpt_rconst(5.0),
	      "abs(-5.0) == 5.0");

	CHECK(fixedpt_abs(fixedpt_rconst(5.0)) == fixedpt_rconst(5.0),
	      "abs(5.0) == 5.0");

	CHECK(fixedpt_abs(0) == 0,
	      "abs(0.0) == 0.0");

	CHECK(fixedpt_abs(-FIXEDPT_ONE) == FIXEDPT_ONE,
	      "abs(-1.0) == 1.0");
}

static void test_muli_divi(void) {
	CHECK(fixedpt_muli(fixedpt_rconst(2.5), 2) == fixedpt_rconst(5.0),
	      "muli(2.5, 2) == 5.0");

	CHECK(fixedpt_muli(fixedpt_rconst(2.5), -2) == fixedpt_rconst(-5.0),
	      "muli(2.5, -2) == -5.0");

	CHECK(fixedpt_divi(fixedpt_rconst(5.0), 2) == fixedpt_rconst(2.5),
	      "divi(5.0, 2) == 2.5");

	CHECK(fixedpt_divi(fixedpt_rconst(-5.0), 2) == fixedpt_rconst(-2.5),
	      "divi(-5.0, 2) == -2.5");
}

int main() {
	test_floor();
	test_ceil();
	test_mul();
	test_div();
	test_abs();
	test_muli_divi();

	printf("\n=== RESULTS ===\n");
	printf("Tests: %d, Passed: %d, Failed: %d\n",
	       tests, tests - failures, failures);

	if (failures == 0) {
		printf("ALL TESTS PASSED!\n");
		return 0;
	} else {
		printf("SOME TESTS FAILED!\n");
		return 1;
	}
}
