#pragma once

#include <stddef.h>

#include "unity.h"

#ifndef CASE_TAG
#error "Define CASE_TAG, the tag of the cases, before including case.h"
#endif

#ifdef ESP_PLATFORM
#define CASE(name, description) TEST_CASE(description, CASE_TAG)
#else
struct host_case {
	void (*run)(void);
	const char* name;
	int line;
	struct host_case* next;
};
static struct host_case* host_cases;
static struct host_case** last_host_case = &host_cases;

#define CASE(name, description)                                          \
	static void name(void);                                              \
	static struct host_case name##_case = {name, #name, __LINE__, NULL}; \
	__attribute__((constructor)) static void name##_registers(void) {    \
		*last_host_case = &name##_case;                                  \
		last_host_case = &name##_case.next;                              \
	}                                                                    \
	static void name(void)

void setUp(void) {}
void tearDown(void) {}

int main(void) {
	UnityBegin(__BASE_FILE__);
	for (const struct host_case* each = host_cases; each; each = each->next) {
		UnityDefaultTestRun(each->run, each->name, each->line);
	}
	return UNITY_END();
}
#endif
