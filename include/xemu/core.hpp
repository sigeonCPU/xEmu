#pragma once
#include <iosfwd>
#include <string>
#include <string_view>
namespace xemu {
struct StepResult;
enum class RunStopReason;
void print_instruction(std::ostream&, const StepResult&);
std::string_view stop_reason(RunStopReason);
[[nodiscard]] std::string version_line();
[[nodiscard]] std::string banner();
[[nodiscard]] std::string help();
[[nodiscard]] int demo(std::ostream& output);
}
