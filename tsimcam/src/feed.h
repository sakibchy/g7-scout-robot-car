// Live feed: posts a small status message to the G7 Scout page on sakibchy.pages.dev over HTTPS.
// Contract: docs/feed-api.md. Off unless FEED_KEY is set (in secrets.h) and the board is on a network
// with internet (home WiFi or the phone hotspot). Never drives anything; read-only for the page.
#pragma once
#include <stddef.h>
#include <stdint.h>

void feedInit();
// Video and the feed can't both hold their memory at once (tested 2026-12-15: the board ran out of RAM).
// A video viewer calls feedPauseForVideo() before streaming: it asks the feed to close its HTTPS
// connection and waits (up to timeoutMs) until it has. feedResume() when the viewer leaves.
bool feedPauseForVideo(uint32_t timeoutMs);
void feedResume();
size_t feedStatusJson(char *out, size_t n);   // "feed":{...} object for /status
