#pragma once
// =============================================================================
// scpi_commands.h — SCPI command registry interface.
// To add a command: edit scpi_commands.cpp only.
// =============================================================================

struct ScpiEntry {
    const char* command;
    const char* (*handler)(const char* cmd);
    const char* description;
};

extern const ScpiEntry g_scpiRegistry[];
extern const int       g_scpiRegistrySize;
