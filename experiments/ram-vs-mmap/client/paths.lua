-- wrk script: sends GET requests for the paths listed in a file, in order,
-- each thread starting at a different offset. Prints one RESULT line.
local threads = {}
local counter = 0

function setup(thread)
	thread:set("id", counter)
	counter = counter + 1
	table.insert(threads, thread)
end

local paths = {}
local idx = 0

function init(args)
	for line in io.lines(args[1]) do
		if #line > 0 then paths[#paths + 1] = line end
	end
	idx = (id * 7919) % #paths
end

function request()
	idx = idx % #paths + 1
	return wrk.format("GET", paths[idx])
end

function done(summary, latency, requests)
	local e = summary.errors
	io.write(string.format(
		"RESULT requests=%d duration_us=%d rps=%.1f p50_us=%d p99_us=%d status_errors=%d socket_errors=%d\n",
		summary.requests, summary.duration, summary.requests / (summary.duration / 1e6),
		latency:percentile(50), latency:percentile(99), e.status,
		e.connect + e.read + e.write + e.timeout))
end
