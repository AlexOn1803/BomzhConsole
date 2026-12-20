#pragma once
#include <stdint.h>
#include <string>
// Java games (.jar in /java on the SD card) run in the bzjvm virtual machine.
bool javaJarInfo(const char* path, std::string& name, std::string& vendor, uint16_t** icon, uint8_t* iw, uint8_t* ih);
void javaRun(const std::string& file, const std::string& title);   // never returns
