#ifndef CONFLICTS_CONFLICTS_H
#define CONFLICTS_CONFLICTS_H

/* The levels of a conflict, lowest first, as the C widgets take them. */

typedef enum {
	CONFLICT_LEVEL_OTHER,
	CONFLICT_LEVEL_PROXIMATE,
	CONFLICT_LEVEL_ADVISORY,
	CONFLICT_LEVEL_ALERT,
} conflict_level_t;

#endif
