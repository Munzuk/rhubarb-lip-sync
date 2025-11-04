#include "pocketSphinxCache.h"

// Initialize static members
std::mutex PocketSphinxDecoderCache::mutex_;
PocketSphinxDecoderCache::DecoderPool PocketSphinxDecoderCache::pool_;
