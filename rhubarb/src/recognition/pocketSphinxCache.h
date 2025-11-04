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

	static std::mutex mutex_;
	static DecoderPool pool_;

public:
	// Prevent instantiation
	PocketSphinxDecoderCache() = delete;

	// Acquire a decoder from the global cache
	static lambda_unique_ptr<ps_decoder_t> acquire(
		const std::string& configKey,
		std::function<lambda_unique_ptr<ps_decoder_t>()> factory
	) {
		std::lock_guard<std::mutex> lock(mutex_);

		// Initialize or reset pool if configuration changed
		if (!pool_.isValid || pool_.configKey != configKey) {
			if (pool_.isValid) {
				logging::debugFormat(
					"Decoder cache: configuration changed, clearing {} cached decoders",
					pool_.decoders.size()
				);
			}
			pool_.configKey = configKey;
			pool_.factory = factory;
			pool_.decoders = std::stack<lambda_unique_ptr<ps_decoder_t>>();
			pool_.totalCreated = 0;
			pool_.isValid = true;
		}

		// Try to reuse a decoder from the cache
		if (!pool_.decoders.empty()) {
			logging::debug("Decoder cache: reusing cached decoder");
			auto decoder = std::move(pool_.decoders.top());
			pool_.decoders.pop();
			return decoder;
		}

		// Create a new decoder
		pool_.totalCreated++;
		logging::infoFormat(
			"Decoder cache: loading acoustic model (decoder #{}, will be cached for reuse)",
			pool_.totalCreated
		);
		
		return pool_.factory();
	}

	// Return a decoder to the cache for reuse
	static void release(lambda_unique_ptr<ps_decoder_t> decoder) {
		std::lock_guard<std::mutex> lock(mutex_);
		if (pool_.isValid && decoder) {
			logging::debug("Decoder cache: returning decoder to cache");
			pool_.decoders.push(std::move(decoder));
		}
	}

	// Clear the cache
	static void clear() {
		std::lock_guard<std::mutex> lock(mutex_);
		if (pool_.isValid) {
			logging::debugFormat("Decoder cache: clearing {} cached decoders", pool_.decoders.size());
			pool_ = DecoderPool();
		}
	}

	// Get cache statistics
	static size_t getCachedCount() {
		std::lock_guard<std::mutex> lock(mutex_);
		return pool_.isValid ? pool_.decoders.size() : 0;
	}

	static int getTotalCreated() {
		std::lock_guard<std::mutex> lock(mutex_);
		return pool_.isValid ? pool_.totalCreated : 0;
	}
};
