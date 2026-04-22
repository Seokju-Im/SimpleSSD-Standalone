/*
 * Copyright (C) 2017 CAMELab
 *
 * This file is part of SimpleSSD.
 *
 * SimpleSSD is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * SimpleSSD is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with SimpleSSD.  If not, see <http://www.gnu.org/licenses/>.
 */

#include <iostream>
#include "sim/standalone_runner.hh"

int main(int argc, char *argv[]) {
  std::cout << "SimpleSSD Standalone v2.0" << std::endl;

  // Check argument
  if (argc != 4) {
    std::cerr << " Invalid number of argument!" << std::endl;
    std::cerr << "  Usage: simplessd-standalone <Simulation configuration "
                 "file> <SimpleSSD configuration file> <Output directory>"
              << std::endl;

    return 1;
  }

  StandaloneRunOptions options;
  options.sim_config_path = argv[1];
  options.simplessd_config_path = argv[2];
  options.output_dir = argv[3];
  return RunStandaloneWithOptions(options);
}
