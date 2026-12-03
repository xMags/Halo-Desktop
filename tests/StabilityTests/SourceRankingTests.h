#pragma once

// The source ranking rule and the line it ranks for: every case of the
// reference's shared `source-ranking.json` (SourceRankingVectors.h), the
// ranking inputs as the query string carries them, the server's `halo`
// annotation as the stream parser reads it, and the playback line sampler
// (the reference's `lineSampler.test.ts`).
void RunSourceRankingTests();
