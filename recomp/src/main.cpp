#include <stdio.h>
#include <stdlib.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "recomp/c_emitter.h"
#include "recomp/elf_loader.h"
#include "recomp/function_analyzer.h"
#include "recomp/mips_decoder.h"

namespace {

struct Options {
  std::string elf_path;
  std::string out_dir;
  std::string manifest_path;
  std::string log_path;
  uint32_t entry_override = 0;
  bool have_entry_override = false;
  bool quiet = false;
};

void Usage(const char *argv0) {
  fprintf(stderr,
          "usage: %s --elf <path> --out <dir> [options]\n"
          "  --entry <addr>      override the ELF entry point\n"
          "  --manifest <path>   write a JSON manifest (no code/data bytes)\n"
          "  --log <path>        also write the diagnostic log to a file\n"
          "  --quiet             suppress stdout diagnostics\n",
          argv0);
}

bool ParseU32(const char *text, uint32_t *out) {
  if (text == nullptr || *text == '\0')
    return false;
  char *end = nullptr;
  const unsigned long value = strtoul(text, &end, 0);
  if (end == text || *end != '\0' || value > 0xFFFFFFFFul)
    return false;
  *out = static_cast<uint32_t>(value);
  return true;
}

bool ParseArgs(int argc, char **argv, Options *options) {
  for (int i = 1; i < argc; ++i) {
    const std::string arg = argv[i];
    if (arg == "--elf" && i + 1 < argc) {
      options->elf_path = argv[++i];
    } else if (arg == "--out" && i + 1 < argc) {
      options->out_dir = argv[++i];
    } else if (arg == "--manifest" && i + 1 < argc) {
      options->manifest_path = argv[++i];
    } else if (arg == "--log" && i + 1 < argc) {
      options->log_path = argv[++i];
    } else if (arg == "--entry" && i + 1 < argc) {
      if (!ParseU32(argv[++i], &options->entry_override))
        return false;
      options->have_entry_override = true;
    } else if (arg == "--quiet") {
      options->quiet = true;
    } else if (arg == "--help") {
      Usage(argv[0]);
      exit(0);
    } else {
      return false;
    }
  }
  return !options->elf_path.empty() && !options->out_dir.empty();
}

struct Log {
  bool quiet = false;
  std::ofstream file;
  void Line(const std::string &line) {
    if (!quiet) {
      fprintf(stdout, "%s\n", line.c_str());
      fflush(stdout);
    }
    if (file.is_open())
      file << line << "\n";
  }
};

std::string Hex(uint32_t value) {
  char buffer[16];
  snprintf(buffer, sizeof(buffer), "0x%08X", value);
  return std::string(buffer);
}

}  // namespace

int main(int argc, char **argv) {
  Options options;
  if (!ParseArgs(argc, argv, &options)) {
    Usage(argv[0]);
    return 2;
  }

  Log log;
  log.quiet = options.quiet;
  if (!options.log_path.empty()) {
    log.file.open(options.log_path, std::ios::binary | std::ios::trunc);
    if (!log.file) {
      fprintf(stderr, "cannot open log file\n");
      return 2;
    }
  }

  recomp::ElfImage image;
  std::string error;
  if (!recomp::LoadElf(options.elf_path, &image, &error)) {
    log.Line("ELF load failed: " + error);
    return 1;
  }

  const uint32_t entry =
      options.have_entry_override ? options.entry_override : image.entry;

  log.Line("ELF loaded: type=ET_EXEC machine=EM_MIPS entry=" + Hex(entry));
  log.Line("segments=" + std::to_string(image.segments.size()) +
           " sections=" + std::to_string(image.sections.size()) +
           " symbols=" + std::to_string(image.symbols.size()) +
           " relocations=" + std::to_string(image.relocations.size()));
  for (size_t i = 0; i < image.segments.size(); ++i) {
    const recomp::ElfSegment &segment = image.segments[i];
    log.Line("segment[" + std::to_string(i) + "] vaddr=" + Hex(segment.vaddr) +
             " filesz=" + std::to_string(segment.filesz) +
             " memsz=" + std::to_string(segment.memsz) +
             " flags=" + std::to_string(segment.flags));
  }

  recomp::FunctionAnalyzer analyzer(image, entry);
  recomp::AnalysisResult analysis = analyzer.Analyze();
  for (const std::string &diagnostic : analysis.diagnostics) {
    log.Line("analysis: " + diagnostic);
  }
  log.Line("analysis: functions=" + std::to_string(analysis.functions.size()) +
           " instructions=" + std::to_string(analysis.instruction_count) +
           " unsupported=" + std::to_string(analysis.unknown_count));
  if (!analysis.ok) {
    log.Line("analysis failed: no functions discovered");
    return 1;
  }

  std::error_code ec;
  std::filesystem::create_directories(options.out_dir, ec);
  if (ec) {
    log.Line("cannot create output directory");
    return 1;
  }
  const std::string output_path =
      (std::filesystem::path(options.out_dir) / "downhill_generated.c")
          .string();

  recomp::CEmitter emitter(image, analysis, entry);
  if (!emitter.Emit(output_path, &error)) {
    log.Line("emit failed: " + error);
    return 1;
  }
  log.Line("emitted " + output_path);

  std::string manifest_path = options.manifest_path;
  if (manifest_path.empty()) {
    manifest_path =
        (std::filesystem::path(options.out_dir) / "downhill_manifest.json")
            .string();
  }
  std::ofstream manifest(manifest_path, std::ios::binary | std::ios::trunc);
  if (!manifest) {
    log.Line("cannot open manifest for writing");
    return 1;
  }
  manifest << "{\n"
           << "  \"tool\": \"downhill-recomp\",\n"
           << "  \"version\": \"0.1.0\",\n"
           << "  \"entry\": \"" << Hex(entry) << "\",\n"
           << "  \"segments\": " << image.segments.size() << ",\n"
           << "  \"sections\": " << image.sections.size() << ",\n"
           << "  \"symbols\": " << image.symbols.size() << ",\n"
           << "  \"relocations\": " << image.relocations.size() << ",\n"
           << "  \"functions\": " << analysis.functions.size() << ",\n"
           << "  \"instructions\": " << analysis.instruction_count << ",\n"
           << "  \"unsupported_instructions\": " << analysis.unknown_count
           << ",\n"
           << "  \"diagnostics\": " << analysis.diagnostics.size() << "\n"
           << "}\n";
  manifest.close();
  log.Line("wrote manifest " + manifest_path);
  log.Line("recompiler finished successfully");
  return 0;
}