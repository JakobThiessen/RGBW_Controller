#pragma once

/*
 * Onboard LEDs of the SuperMini: show the Thread role for a few seconds after boot
 * (slow blink = end device, fast blink = router). Returns immediately.
 */
void status_led_show_role(bool router);
