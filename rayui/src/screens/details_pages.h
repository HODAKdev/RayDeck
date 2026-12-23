#pragma once

// Text pages of the game details: hardware requirements and what the players wrote on Steam

enum DetailsPage { PAGE_OVERVIEW, PAGE_REQUIREMENTS, PAGE_REVIEWS, PAGE_COUNT };

void DetailsPagesReset(void);                       // Another game
void DetailsPageOpen(int page);                     // Shown from the top, fades in
void DetailsPageUpdate(int page, float dt);         // Every frame while it is shown (loads it the first time)
void DetailsPageScroll(float pixels);
bool DetailsPageCanScroll(void);                    // Longer than its box
bool DetailsPageAtTop(void);
bool DetailsPageAtBottom(void);
void DrawDetailsPage(int page, bool focused);
