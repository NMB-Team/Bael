#pragma once

#ifdef __cplusplus
extern "C" {
#endif

void bael_jobs_shutdown(void);

#ifdef __cplusplus
}

#include "jobs.h"

bool bael_can_run_jobs();
bool bael_run_jobs(unsigned workers, size_t count, size_t minGrain, void* payload, bael::jobs::Kernel kernel,
	void* source, void* destination);
#endif
