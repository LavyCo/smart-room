#ifndef RUNTIME_STATE_H
#define RUNTIME_STATE_H

/*
 * Atomically publish runtime state.
 *
 * Returns 0 on success or -1 on failure.
 * The destination directory must already exist.
 */
int runtime_state_write(const char *path, const char *data);

#endif
