#pragma once

#include "Sink.h"
#include <memory>
#include "Formatter.h"

namespace logging {
	enum class Level;

	// A sink decorator that filters log entries by minimum level.
	// Only entries with a level at or above the specified minimum level are forwarded to the inner sink.
	// Useful for controlling verbosity of log output.
	class LevelFilter : public Sink {
	public:
		LevelFilter(std::shared_ptr<Sink> innerSink, Level minLevel);
		void receive(const Entry& entry) override;
	private:
		std::shared_ptr<Sink> innerSink;
		Level minLevel;
	};

	// A sink that writes formatted log entries to an output stream.
	// Each entry is formatted using the provided formatter and written to the stream followed by a newline.
	class StreamSink : public Sink {
	public:
		StreamSink(std::shared_ptr<std::ostream> stream, std::shared_ptr<Formatter> formatter);
		void receive(const Entry& entry) override;
	private:
		std::shared_ptr<std::ostream> stream;
		std::shared_ptr<Formatter> formatter;
	};

	// A specialized StreamSink that writes to standard error (stderr).
	// Convenience class for the common case of logging to stderr.
	class StdErrSink : public StreamSink {
	public:
		explicit StdErrSink(std::shared_ptr<Formatter> formatter);
	};

}
