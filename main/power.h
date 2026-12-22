#ifndef POWER_H
#define POWER_H

// Deep-sleep policy: sleep on battery after an idle timeout, never while on USB or linked.
void power_init(void);

// Reset the idle timer (a button press, a wake, a game link — anything that counts as use).
void power_note_activity(void);

#endif /* POWER_H */
