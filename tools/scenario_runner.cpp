#include "edgesense/fault/fault_scenario.hpp"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
  const std::filesystem::path output_dir = argc > 1 ? argv[1] : "reports";
  std::filesystem::create_directories(output_dir);
  const auto results = edgesense::fault::run_campaign();

  std::ofstream json(output_dir / "fault_campaign_raw.json");
  json << edgesense::fault::to_json(results) << '\n';

  std::ofstream diagnostics(output_dir / "diagnostics.log");
  diagnostics << "EdgeSense-TestLab diagnostic capture\n";
  diagnostics << "schema=edgesense.fault-campaign.v1\n";
  diagnostics << "campaign_id=edgesense_fault_campaign_v1\n";
  bool all_detected = true;
  for (const auto& result : results) {
    diagnostics << "fault=" << result.name << " detected=" << std::boolalpha << result.detected
                << " evidence=" << result.evidence
                << " health=" << result.health.state << '\n';
    all_detected = all_detected && result.detected;
  }

  std::cout << "Executed " << results.size() << " deterministic fault scenarios: "
            << (all_detected ? "PASS" : "FAIL") << '\n';
  return all_detected ? 0 : 1;
}
