#include "pages.h"

const Page* const PAGES[] = { &PAGE_RACE, &PAGE_ENGINE, &PAGE_FUEL, &PAGE_DIAG };
const int PAGE_COUNT = sizeof(PAGES) / sizeof(PAGES[0]);
