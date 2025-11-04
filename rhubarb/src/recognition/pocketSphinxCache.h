#pragma once

#include <memory>
#include <mutex>
#include <stack>
#include <string>
#include <functional>
#include "pocketSphinxTools.h"
#include "logging/logging.h"

// ============================================================================
// Global decoder cache for reusing PocketSphinx decoders
// This cache stores decoders to avoid reloading the acoustic model from disk
// ============================================================================

class PocketSphinxDecoderCache {
private:
	struct DecoderPool {
		std::string configKey;
		std::stack<lambda_unique_ptr<ps_decoder_t>> decoders;
		std::function<lambda_unique_ptr<ps_decoder_t>()> factory;
		int totalCreated = 0;
		bool isValid = false;
	};

	// Use pointers to avoid static destruction order issues
	static std::mutex* getMutex() {
		static std::mutex* mutex = new std::mutex();
		return mutex;
	}

	static DecoderPool* getPool() {
		static DecoderPool* pool = new DecoderPool();
		return pool;
	}

public:
	// Prevent instantiation
	PocketSphinxDecoderCache() = delete;

	// Acquire a decoder from the global cache
	static lambda_unique_ptr<ps_decoder_t> acquire(
		const std::string& configKey,
		std::function<lambda_unique_ptr<ps_decoder_t>()> factory
	) {
		std::lock_guard<std::mutex> lock(*getMutex());
		DecoderPool* pool = getPool();

		// Initialize or reset pool if configuration changed
		if (!pool->isValid || pool->configKey != configKey) {
			if (pool->isValid) {
				logging::debugFormat(
					"Decoder cache: configuration changed, clearing {} cached decoders",
					pool->decoders.size()
				);
			}
			pool->configKey = configKey;
			pool->factory = factory;
			pool->decoders = std::stack<lambda_unique_ptr<ps_decoder_t>>();
			pool->totalCreated = 0;
			pool->isValid = true;
		}

		// Try to reuse a decoder from the cache
		if (!pool->decoders.empty()) {
			logging::debug("Decoder cache: reusing cached decoder");
			auto decoder = std::move(pool->decoders.top());
			pool->decoders.pop();
			return decoder;
		}

		// Create a new decoder
		pool->totalCreated++;
		logging::infoFormat(
			"Decoder cache: loading acoustic model (decoder #{}, will be cached for reuse)",
			pool->totalCreated
		);
		
		return pool->factory();
	}

	// Return a decoder to the cache for reuse
	static void release(lambda_unique_ptr<ps_decoder_t> decoder) {
		std::lock_guard<std::mutex> lock(*getMutex());
		DecoderPool* pool = getPool();
		if (pool->isValid && decoder) {
			logging::debug("Decoder cache: returning decoder to cache");
			pool->decoders.push(std::move(decoder));
		}
	}

	// Clear the cache
	static void clear() {
		std::lock_guard<std::mutex> lock(*getMutex());
		DecoderPool* pool = getPool();
		if (pool->isValid) {
			logging::debugFormat("Decoder cache: clearing {} cached decoders", pool->decoders.size());
			// Explicitly clear the stack to ensure proper cleanup
			while (!pool->decoders.empty()) {
				pool->decoders.pop();
			}
			pool->configKey.clear();
			pool->factory = nullptr;
			pool->totalCreated = 0;
			pool->isValid = false;
		}
	}

	// Get cache statistics
	static size_t getCachedCount() {
		std::lock_guard<std::mutex> lock(*getMutex());
		DecoderPool* pool = getPool();
		return pool->isValid ? pool->decoders.size() : 0;
	}

	static int getTotalCreated() {
		std::lock_guard<std::mutex> lock(*getMutex());
		DecoderPool* pool = getPool();
		return pool->isValid ? pool->totalCreated : 0;
	}
};
