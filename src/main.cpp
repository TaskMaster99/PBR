#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <ios>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>
#include <sys/resource.h>

#include <sys/mman.h>


namespace fs = std::filesystem;

class FileDescriptor {
private:
  int fd = -1;

public:
  constexpr FileDescriptor() noexcept = default;
  constexpr explicit FileDescriptor(const int fd_) noexcept : fd(fd_) {};

  constexpr FileDescriptor(const FileDescriptor &filed) noexcept = delete;
  constexpr FileDescriptor &
  operator=(const FileDescriptor &filed) noexcept = delete;

  constexpr FileDescriptor(FileDescriptor &&filed) noexcept {
    fd = filed.fd;
    filed.fd = -1;
  };
  constexpr FileDescriptor &operator=(FileDescriptor &&filed) noexcept {
    if (this != &filed) {
      if (fd >= 0)
        close(fd);
      fd = filed.fd;
      filed.fd = -1;
    }
    return *this;
  };

  int get() const noexcept { return fd; };
  bool valid() const noexcept { return fd >= 0; };

  ~FileDescriptor() {
    if (fd >= 0)
      close(fd);
  };
};

#define MiB(a) a * 1024 * 1024

std::optional<std::string> LoadCharFile(const char *filepath) {
  std::ifstream file{filepath};

  if (file.is_open() == false) {
    std::fprintf(stderr, "Error details : %s\n", std::strerror(errno));
    return {};
  }

  std::string buffer;

  char c;
  while (file.get(c)) {
    buffer += c;
  }

  if (file.bad()) {
    std::fprintf(stderr, "Error details : %s\n", std::strerror(errno));
    return {};
  }

  return buffer;
}

std::optional<std::string> LoadLineFile(const char *filepath) {
  std::ifstream file{filepath};

  if (file.is_open() == false) {
    std::fprintf(stderr, "Error details : %s\n", std::strerror(errno));
    return {};
  }

  std::string buffer{};

  std::string lineBuffer{};

  while (std::getline(file, lineBuffer, '\n')) {
    buffer.append(lineBuffer);
    if (!file.eof())
      buffer.append("\n");
  }

  if (file.bad()) {
    std::fprintf(stderr, "Error details : %s\n", std::strerror(errno));
    return {};
  }

  return buffer;
}

std::optional<std::string> LoadBulkFile(const char *filepath) {
  std::ifstream file{filepath, std::ios::binary | std::ios::ate};
  if (file.is_open() == false) {
    std::fprintf(stderr, "Error details : %s\n", std::strerror(errno));
    return {};
  }

  std::string buffer;

  const std::streamsize file_size = static_cast<std::streamsize>(file.tellg());
  if (file_size < 0) {
    std::fprintf(stderr, "Failed to retrieve file size.\n");
    return {};
  } else if (buffer.max_size() < static_cast<std::size_t>(file_size)) {
    std::fprintf(stderr, "The file size exceed the capacity of the buffer.\n");
    return {};
  } else if (file.bad()) {
    std::fprintf(stderr, "Error details : %s\n", std::strerror(errno));
    return {};
  }

  buffer.resize(file_size);

  file.seekg(0);
  if (file.fail()) {
    std::fprintf(stderr, "Error details : %s\n", std::strerror(errno));
    return {};
  }

  file.read(buffer.data(), file_size);
  if (file.fail()) {
    std::fprintf(stderr, "Error details : %s\n", std::strerror(errno));
    return {};
  }

  return buffer;
}

std::optional<std::string> LoadBulkOptFile(const char *filepath) {
  std::ifstream file{filepath, std::ios::binary | std::ios::ate};

  if (file.is_open() == false) {
    std::fprintf(stderr, "Error details : %s\n", std::strerror(errno));
    return {};
  }
  std::string buffer;
  const std::streamsize file_size = static_cast<std::streamsize>(file.tellg());

  if (file_size < 0) {
    std::fprintf(stderr, "Failed to retrieve file size.\n");
    return {};
  } else if (buffer.max_size() < static_cast<std::size_t>(file_size)) {
    std::fprintf(stderr, "The file size exceed the capacity of the buffer.\n");
    return {};
  }

  file.seekg(0);
  if (file.fail()) {
    std::fprintf(stderr, "Error details : %s\n", std::strerror(errno));
    return {};
  }

  buffer.resize_and_overwrite(
      static_cast<std::size_t>(file_size),
      [&](char *c, std::streamsize n) -> std::streamsize {
        file.read(c, n);
        return file.gcount();
      });

  if (file.fail()) {
    std::fprintf(stderr, "Error details : %s\n", std::strerror(errno));
    return {};
  }

  return buffer;
}



std::optional<std::size_t> GetFileSize(const int fd) {

  struct stat info{};

  int status = fstat(fd, &info);

  if (status < 0) {
    std::printf("Error details : %s.\n", std::strerror(errno));
    return {};
  }

  if (!S_ISREG(info.st_mode)) {
    std::printf("We didn't open a file.\n");
    return {};
  }

  if (info.st_size < 0) {
    std::printf("Incorrect size.\n");
    return {};
  }

  return static_cast<std::size_t>(info.st_size);
}

std::size_t ReadExact(FileDescriptor &fd, char *destination,
                      std::size_t count) {
  std::size_t counted{0L};

  while (counted < count) {
    const std::size_t remaining = count - counted;

    const ssize_t result =
        read(fd.get(), destination + counted,
             std::min(remaining, static_cast<std::size_t>(0x7ffff000)));

    if (result > 0) {
      counted += static_cast<std::size_t>(result);
    } else if (result == 0) {
      return 0;
    } else {
      if (errno != EINTR) {
        std::printf("Error details : %s.\n", std::strerror(errno));
        return 0;
      }
    }
  }
  return counted;
}

std::optional<std::string> LoadBulkPOSIXFile(const char *filepath) {
  FileDescriptor fd{open(filepath, O_RDONLY | O_CLOEXEC)};

  if (!fd.valid()) {
    std::fprintf(stderr, "Error details : %s\n", std::strerror(errno));
    return {};
  }

  std::string buffer;

  const auto file_size = GetFileSize(fd.get());

  if (!file_size.has_value()) {
    std::printf("Failed to retreive the file size.\n");
    return {};
  }

  if (buffer.max_size() < file_size.value()) {
    std::fprintf(stderr, "The file size exceed the capacity of the buffer.\n");
    return {};
  }

  buffer.resize_and_overwrite(file_size.value(),
                              [&](char *c, std::size_t n) -> std::size_t {
                                return ReadExact(fd, c, n);
                              });

  return buffer;
}

class MappedFile
{
    private:
    void* address = MAP_FAILED;
    std::size_t size_ = 0;

    public:
    MappedFile() noexcept = default;
    MappedFile(void* addr, const std::size_t s) noexcept : address(addr)  
    {
        size_ = address != MAP_FAILED ? s : 0;
    };

    MappedFile(const MappedFile& map) = delete;
    MappedFile& operator=(const MappedFile& map) = delete;

    MappedFile(MappedFile&& map) noexcept
    {
        address = map.address;
        size_ = map.size_;

        map.address = MAP_FAILED;
        map.size_ = 0;
    }
    MappedFile& operator=(MappedFile&& map) noexcept
    {
        if(this != &map)
        {
            auto tempAddr = address;
            auto tempSize = size_;

            address = map.address;
            size_ = map.size_;

            map.address = MAP_FAILED;
            map.size_ = 0;

            if(tempAddr != MAP_FAILED)
                munmap(tempAddr, tempSize);
        }
        return *this;
    }

    const char* data() const noexcept
    {
        return address != MAP_FAILED ? static_cast<const char*>(address) : nullptr;
    }

    std::size_t size() const noexcept
    {
        return size_;
    }

    bool empty() const noexcept
    {
        return size_ == 0 && address == MAP_FAILED;
    }

    std::string_view view() const noexcept
    {
        return address != MAP_FAILED ? std::string_view{static_cast<const char*>(address), size_} : std::string_view{};
    }

    ~MappedFile()
    {
        if(address != MAP_FAILED)
        {
            if(munmap(address, size_) < 0)
            {
                std::fprintf(stderr, "Error details : %s\n", std::strerror(errno));
            }
        }
    }
};






std::optional<MappedFile> LoadMMapFile(const char *filepath)
{
  FileDescriptor fd{open(filepath, O_RDONLY | O_CLOEXEC)};

  if (!fd.valid()) {
    std::fprintf(stderr, "Error details : %s\n", std::strerror(errno));
    return {};
  }

  const auto file_size = GetFileSize(fd.get());

  if (!file_size.has_value()) {
    std::printf("Failed to retreive the file size.\n");
    return {};
  }

  if(file_size.value() == 0)
  {
    return MappedFile{};
  }

  auto addr = mmap(nullptr, file_size.value(), PROT_READ, MAP_PRIVATE, fd.get(), 0);


  if(addr == MAP_FAILED)
  {
    return {};
  }

  return MappedFile{addr, file_size.value()};
}

std::uint64_t ComputeCheckSum(std::string_view data)
{
    std::uint64_t checkSum = 0;
    for(std::size_t i = 0; i < data.size(); ++i)
    {
        checkSum += static_cast<std::uint64_t>(static_cast<std::uint8_t>(data[i]));
    }

    return checkSum;
}

struct TimeStats
{
  std::double_t min_time;
  std::double_t max_time;
  std::double_t mean_time;
  std::double_t median_time;
};

struct BenchmarkResult 
{

  TimeStats loading;
  TimeStats processing;
  TimeStats total;

  std::double_t throughtput;
  std::uint64_t checkSum;
};

void warmUp(const char* filepath) {
  for (auto i = 0ULL; i < 3; ++i) {
    auto buffer = LoadBulkFile(filepath);
  }
}

template <typename Loader>
BenchmarkResult Benchmark(Loader &loader, const char *filepath,
                          const std::uint64_t nsamples) 
{
  std::vector<std::double_t> loading(nsamples);
  std::vector<std::double_t> processing(nsamples);
  std::vector<std::double_t> total(nsamples);

  std::uint64_t checksum = 0ULL;

  for (auto i = 0ULL; i < nsamples; ++i) 
  {
    auto t0 = std::chrono::steady_clock::now();
    auto buffer = loader(filepath);
    auto t1 = std::chrono::steady_clock::now();
    checksum += ComputeCheckSum({buffer.value().data(), buffer.value().size()});
    auto t2 = std::chrono::steady_clock::now();

    loading[i] =
        std::chrono::duration<std::double_t, std::milli>(t1 - t0).count();

    processing[i] =
        std::chrono::duration<std::double_t, std::milli>(t2 - t1).count();

    total[i] =
        std::chrono::duration<std::double_t, std::milli>(t2 - t0).count();
  }

  std::sort(loading.begin(), loading.end());
  std::sort(processing.begin(), processing.end());
  std::sort(total.begin(), total.end());

  std::double_t lmin = loading[0];
  std::double_t lmax = loading[nsamples - 1];

  std::double_t lmean =
      std::accumulate(loading.begin(), loading.end(), 0.0) / nsamples;

  std::double_t lmedian =
      nsamples % 2
          ? loading[(nsamples - 1) / 2]
          : (loading[(nsamples) / 2] + loading[(nsamples) / 2 - 1]) / 2;


  std::double_t pmin = processing[0];
  std::double_t pmax = processing[nsamples - 1];

  std::double_t pmean =
      std::accumulate(processing.begin(), processing.end(), 0.0) / nsamples;

  std::double_t pmedian =
      nsamples % 2
          ? processing[(nsamples - 1) / 2]
          : (processing[(nsamples) / 2] + processing[(nsamples) / 2 - 1]) / 2;


  std::double_t tmin = total[0];
  std::double_t tmax = total[nsamples - 1];

  std::double_t tmean =
      std::accumulate(total.begin(), total.end(), 0.0) / nsamples;

  std::double_t tmedian =
      nsamples % 2
          ? total[(nsamples - 1) / 2]
          : (total[(nsamples) / 2] + total[(nsamples) / 2 - 1]) / 2;


  const std::double_t size = fs::file_size(filepath);
  std::double_t throughtput =
      ((size / (1024.0 * 1024.0 * 1024.0)) / (tmedian / 1000.0));

  return {{lmin, lmax, lmean, lmedian},{pmin, pmax, pmean, pmedian},{tmin, tmax, tmean, tmedian}, throughtput, checksum/nsamples};
}

void printBench(const BenchmarkResult &bm, const char *name) {
  std::printf("*********************************************\n");
  std::printf("Bench Resulut :::: %s ::::))\n", name);
  std::printf("Loading     time(ms)\n");
  std::printf("     min          =  %lf\n", bm.loading.min_time);
  std::printf("     max          =  %lf\n", bm.loading.max_time);
  std::printf("     median       =  %lf\n", bm.loading.median_time);
  std::printf("     mean         =  %lf\n", bm.loading.mean_time);
  std::printf("Processing  time(ms)\n");
  std::printf("     min          =  %lf\n", bm.processing.min_time);
  std::printf("     max          =  %lf\n", bm.processing.max_time);
  std::printf("     median       =  %lf\n", bm.processing.median_time);
  std::printf("     mean         =  %lf\n", bm.processing.mean_time);
  std::printf("Total       time(ms)\n");
  std::printf("     min          =  %lf\n", bm.total.min_time);
  std::printf("     max          =  %lf\n", bm.total.max_time);
  std::printf("     median       =  %lf\n", bm.total.median_time);
  std::printf("     mean         =  %lf\n", bm.total.mean_time);
  std::printf("Throughtput (GiB) =  %lf\n",bm.throughtput);
  std::printf("Checksum          =  %ld\n",bm.checkSum);
  std::printf("*********************************************\n");
  std::printf("\n");
}

void benchAll() {
  auto bulkBenchSmall = Benchmark(LoadBulkFile, "meshes/small.obj", 100);
  auto bulkBenchMedium = Benchmark(LoadBulkFile, "meshes/medium.obj", 100);
  auto bulkBenchLarge = Benchmark(LoadBulkFile, "meshes/large.obj", 100);
  auto bulkBenchVeryLarge =
      Benchmark(LoadBulkFile, "meshes/very_large.obj", 100);

  std::printf("*********************************************\n");
  printBench(bulkBenchSmall, "bulk-small");
  printBench(bulkBenchMedium, "bulk-med");
  printBench(bulkBenchLarge, "bulk-large");
  printBench(bulkBenchVeryLarge, "bulk-vlarge");
  std::printf("*********************************************\n");


  printf("\n");
  printf("\n");

  auto bulkOptBenchSmall = Benchmark(LoadBulkOptFile, "meshes/small.obj", 100);
  auto bulkOptBenchMedium =
      Benchmark(LoadBulkOptFile, "meshes/medium.obj", 100);
  auto bulkOptBenchLarge = Benchmark(LoadBulkOptFile, "meshes/large.obj", 100);
  auto bulkOptBenchVeryLarge =
      Benchmark(LoadBulkOptFile, "meshes/very_large.obj", 100);

  std::printf("*********************************************\n");
  printBench(bulkOptBenchSmall, "bulk-opt-small");
  printBench(bulkOptBenchMedium, "bulk-opt-med");
  printBench(bulkOptBenchLarge, "bulk-opt-large");
  printBench(bulkOptBenchVeryLarge, "bulk-opt-vlarge");
  std::printf("*********************************************\n");

  printf("\n");
  printf("\n");

  auto PosixBenchSmall =
      Benchmark(LoadBulkPOSIXFile, "meshes/small.obj", 100);
  auto PosixBenchMedium =
      Benchmark(LoadBulkPOSIXFile, "meshes/medium.obj", 100);
  auto PosixBenchLarge =
      Benchmark(LoadBulkPOSIXFile, "meshes/large.obj", 100);
  auto PosixBenchVeryLarge =
      Benchmark(LoadBulkPOSIXFile, "meshes/very_large.obj", 100);

  std::printf("*********************************************\n");
  printBench(PosixBenchSmall, "Posix-small");
  printBench(PosixBenchMedium, "Posix-med");
  printBench(PosixBenchLarge, "Posix-large");
  printBench(PosixBenchVeryLarge, "Posix-vlarge");
  std::printf("*********************************************\n");

  printf("\n");
  printf("\n");


  auto MappedBenchSmall =
      Benchmark(LoadMMapFile, "meshes/small.obj", 100);
  auto MappedBenchMedium =
      Benchmark(LoadMMapFile, "meshes/medium.obj", 100);
  auto MappedBenchLarge =
      Benchmark(LoadMMapFile, "meshes/large.obj", 100);
  auto MappedBenchVeryLarge =
      Benchmark(LoadMMapFile, "meshes/very_large.obj", 100);

  std::printf("*********************************************\n");
  printBench(MappedBenchSmall, "mapp-small");
  printBench(MappedBenchMedium, "mapp-med");
  printBench(MappedBenchLarge, "mapp-large");
  printBench(MappedBenchVeryLarge, "mapp-vlarge");
  std::printf("*********************************************\n");

  printf("\n");
  printf("\n");
}



int main() 
{
    warmUp("meshes/small.obj");
    warmUp("meshes/medium.obj");
    warmUp("meshes/large.obj");
    warmUp("meshes/very_large.obj");

    benchAll();
}