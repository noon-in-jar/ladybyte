#include <climits>
#include <ladybyte/core/system.h>
#include <thread>

#if defined(_WIN32)
#define NOMINMAX
#include <vector>
#include <windows.h>
#elif defined(__APPLE__)
#include <TargetConditionals.h>
#include <mach/mach.h>
#include <sys/sysctl.h>
#elif defined(__EMSCRIPTEN__)
#include <emscripten/threading.h>
#elif defined(__linux__)
#include <fstream>
#include <set>
#include <sstream>
#endif

namespace ladybyte::core {
	namespace {
		constexpr std::string_view platform() {
#if defined(__EMSCRIPTEN__)
			return "Web";
#elif defined(_WIN32)
			return "Windows";
#elif defined(__ANDROID__)
			return "Android";
#elif defined(__linux__)
			return "Linux";
#elif defined(__APPLE__) && TARGET_OS_IOS
			return "iOS";
#elif defined(__APPLE__) && TARGET_OS_OSX
			return "macOS";
#elif defined(__FreeBSD__)
			return "FreeBSD";
#else
			return "Unknown";
#endif
		}

		constexpr std::string_view architecture() {
#if defined(__wasm64__)
			return "wasm64";
#elif defined(__wasm32__)
			return "wasm32";
#elif defined(__aarch64__) || defined(_M_ARM64) || defined(_M_ARM64EC)
			return "arm64";
#elif defined(__arm__) || defined(_M_ARM)
			return "arm";
#elif defined(__x86_64__) || defined(_M_X64)
			return "x86_64";
#elif defined(__i386__) || defined(_M_IX86)
			return "x86";
#elif defined(__riscv)
			return "riscv";
#else
			return "Unknown";
#endif
		}

#if defined(__APPLE__)
		template<typename T>
		std::optional<T> readSysctl(const char *key) {
			T	   value{};
			size_t size = sizeof(value);
			if (sysctlbyname(key, &value, &size, nullptr, 0) == 0 &&
				size == sizeof(value))
				return value;
			return std::nullopt;
		}
#elif defined(__linux__)
		void readLinuxCpu(CpuInfo &cpu) {
			std::ifstream		  input("/proc/cpuinfo");
			std::set<std::string> cores;
			unsigned			  processors = 0;
			unsigned			  known		 = 0;
			for (std::string line; std::getline(input, line);) {
				auto colon = line.find(':');
				if (colon == std::string::npos)
					continue;
				auto key = line.substr(0, colon);
				key.resize(key.find_last_not_of(" \t") + 1);
				auto start = line.find_first_not_of(" \t", colon + 1);
				if (start == std::string::npos)
					continue;
				auto value = line.substr(start);
				if (key == "model name" && !cpu.name)
					cpu.name = value;
				if (key != "processor")
					continue;
				++processors;
				// Each hardware thread on a core reports the same sibling list.
				std::ifstream siblings("/sys/devices/system/cpu/cpu" + value +
									   "/topology/thread_siblings_list");
				std::string	  list;
				if (siblings >> list) {
					cores.insert(list);
					++known;
				}
			}
			if (processors && processors == known)
				cpu.physicalCores = static_cast<unsigned>(cores.size());
			if (!cpu.name) {
				std::ifstream soc("/sys/devices/soc0/machine");
				std::string	  model;
				if (std::getline(soc, model) && !model.empty())
					cpu.name = model;
			}
		}
#endif
	} // namespace

	BuildInfo buildInfo() noexcept {
		return {platform(), architecture(), LADYBYTE_COMPILER,
				LADYBYTE_COMPILER_VERSION, sizeof(void *) * CHAR_BIT};
	}

	CpuInfo cpuInfo() {
		CpuInfo cpu;
#if defined(__EMSCRIPTEN__)
		if (int count = emscripten_num_logical_cores(); count > 0)
			cpu.logicalCores = count;
#else
		if (auto count = std::thread::hardware_concurrency())
			cpu.logicalCores = count;
#endif
#if defined(_WIN32)
		char  name[512]{};
		DWORD size = sizeof(name);
		if (RegGetValueA(HKEY_LOCAL_MACHINE,
						 "HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",
						 "ProcessorNameString", RRF_RT_REG_SZ, nullptr, name,
						 &size) == ERROR_SUCCESS &&
			*name)
			cpu.name = name;
		DWORD bytes = 0;
		GetLogicalProcessorInformationEx(RelationProcessorCore, nullptr,
										 &bytes);
		std::vector<unsigned char> data(bytes);
		auto					   records =
			reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(
				data.data());
		if (bytes && GetLogicalProcessorInformationEx(RelationProcessorCore,
													  records, &bytes)) {
			unsigned count = 0;
			for (DWORD offset = 0; offset < bytes;) {
				auto entry =
					reinterpret_cast<PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX>(
						data.data() + offset);
				++count;
				offset += entry->Size;
			}
			cpu.physicalCores = count;
		}
#elif defined(__APPLE__)
		char   name[256]{};
		size_t size = sizeof(name);
		if (sysctlbyname("machdep.cpu.brand_string", name, &size, nullptr, 0) ==
				0 &&
			*name)
			cpu.name = name;
		cpu.physicalCores = readSysctl<unsigned>("hw.physicalcpu");
#elif defined(__linux__)
		readLinuxCpu(cpu);
#endif
		return cpu;
	}

	MemoryInfo memoryInfo() {
		MemoryInfo memory;
#if defined(_WIN32)
		MEMORYSTATUSEX status{};
		status.dwLength = sizeof(status);
		if (GlobalMemoryStatusEx(&status)) {
			memory.totalBytes	  = status.ullTotalPhys;
			memory.availableBytes = status.ullAvailPhys;
		}
#elif defined(__APPLE__)
		memory.totalBytes			= readSysctl<std::uint64_t>("hw.memsize");
		auto				   host = mach_host_self();
		vm_statistics64_data_t stats{};
		mach_msg_type_number_t count	= HOST_VM_INFO64_COUNT;
		vm_size_t			   pageSize = 0;
		if (host_page_size(host, &pageSize) == KERN_SUCCESS &&
			host_statistics64(host, HOST_VM_INFO64,
							  reinterpret_cast<host_info64_t>(&stats),
							  &count) == KERN_SUCCESS)
			memory.availableBytes =
				(std::uint64_t(stats.free_count) + stats.inactive_count) *
				pageSize;
		mach_port_deallocate(mach_task_self(), host);
#elif defined(__linux__)
		std::ifstream input("/proc/meminfo");
		for (std::string line; std::getline(input, line);) {
			std::istringstream fields(line);
			std::string		   key, unit;
			std::uint64_t	   kb;
			if (!(fields >> key >> kb >> unit) || unit != "kB")
				continue;
			if (key == "MemTotal:")
				memory.totalBytes = kb * 1024;
			if (key == "MemAvailable:")
				memory.availableBytes = kb * 1024;
			if (memory.totalBytes && memory.availableBytes)
				break;
		}
#endif
		return memory;
	}

	std::optional<std::filesystem::space_info>
	storageInfo(const std::filesystem::path &path) {
#if defined(__EMSCRIPTEN__)
		(void) path;
		return std::nullopt;
#else
		std::error_code error;
		auto			space	= std::filesystem::space(path, error);
		constexpr auto	unknown = std::uintmax_t(-1);
		if (error || space.capacity == unknown || space.free == unknown ||
			space.available == unknown)
			return std::nullopt;
		return space;
#endif
	}

} // namespace ladybyte::core
