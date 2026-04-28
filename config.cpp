/*
 * config.cpp — JSON config save/load
 *
 * Uses a minimal JSON writer/parser (no external dependencies).
 * Saves all settings to config.json for persistence between sessions.
 */

#include "config.h"
#include <fstream>
#include <sstream>
#include <iostream>

// Minimal JSON serialization (no external deps)
// For production, use nlohmann/json or rapidjson

bool Config::Save(const char* path)
{
    std::ofstream file(path);
    if (!file.is_open()) return false;

    file << "{\n";

    // Aimbot
    file << "  \"aimbot\": {\n";
    file << "    \"enabled\": "           << (aimbot.enabled ? "true" : "false") << ",\n";
    file << "    \"aim_key\": "           << aimbot.aim_key << ",\n";
    file << "    \"fov\": "               << aimbot.fov << ",\n";
    file << "    \"target_bone\": "       << aimbot.target_bone << ",\n";
    file << "    \"target_lock\": "       << (aimbot.target_lock ? "true" : "false") << ",\n";
    file << "    \"max_distance\": "      << aimbot.max_distance << ",\n";
    file << "    \"smoothing\": "         << aimbot.smoothing << ",\n";
    file << "    \"smooth_type\": "       << aimbot.smooth_type << ",\n";
    file << "    \"curve_strength\": "    << aimbot.curve_strength << ",\n";
    file << "    \"jitter\": "            << aimbot.jitter << ",\n";
    file << "    \"sensitivity_scale\": " << aimbot.sensitivity_scale << ",\n";
    file << "    \"team_check\": "        << (aimbot.team_check ? "true" : "false") << ",\n";
    file << "    \"dead_check\": "        << (aimbot.dead_check ? "true" : "false") << ",\n";
    file << "    \"skip_dbno\": "         << (aimbot.skip_dbno ? "true" : "false") << ",\n";
    file << "    \"visibility_check\": "  << (aimbot.visibility_check ? "true" : "false") << ",\n";
    file << "    \"trigger_bot\": "       << (aimbot.trigger_bot ? "true" : "false") << ",\n";
    file << "    \"trigger_fov\": "       << aimbot.trigger_fov << ",\n";
    file << "    \"trigger_delay\": "     << aimbot.trigger_delay << ",\n";
    file << "    \"recoil_comp\": "       << (aimbot.recoil_comp ? "true" : "false") << ",\n";
    file << "    \"recoil_x\": "          << aimbot.recoil_x << ",\n";
    file << "    \"recoil_y\": "          << aimbot.recoil_y << "\n";
    file << "  },\n";

    // ESP
    file << "  \"esp\": {\n";
    file << "    \"enabled\": "              << (esp.enabled ? "true" : "false") << ",\n";
    file << "    \"box\": "                  << (esp.box ? "true" : "false") << ",\n";
    file << "    \"box_type\": "             << esp.box_type << ",\n";
    file << "    \"box_thickness\": "        << esp.box_thickness << ",\n";
    file << "    \"box_outline\": "          << (esp.box_outline ? "true" : "false") << ",\n";
    file << "    \"health_bar\": "           << (esp.health_bar ? "true" : "false") << ",\n";
    file << "    \"health_text\": "          << (esp.health_text ? "true" : "false") << ",\n";
    file << "    \"skeleton\": "             << (esp.skeleton ? "true" : "false") << ",\n";
    file << "    \"skeleton_thickness\": "   << esp.skeleton_thickness << ",\n";
    file << "    \"name\": "                 << (esp.name ? "true" : "false") << ",\n";
    file << "    \"distance\": "             << (esp.distance ? "true" : "false") << ",\n";
    file << "    \"head_marker\": "          << (esp.head_marker ? "true" : "false") << ",\n";
    file << "    \"head_type\": "            << esp.head_type << ",\n";
    file << "    \"head_radius\": "          << esp.head_radius << ",\n";
    file << "    \"snapline\": "             << (esp.snapline ? "true" : "false") << ",\n";
    file << "    \"snapline_pos\": "         << esp.snapline_pos << ",\n";
    file << "    \"snapline_thickness\": "   << esp.snapline_thickness << ",\n";
    file << "    \"team_check\": "           << (esp.team_check ? "true" : "false") << ",\n";
    file << "    \"dead_check\": "           << (esp.dead_check ? "true" : "false") << ",\n";
    file << "    \"visibility_color\": "     << (esp.visibility_color ? "true" : "false") << ",\n";
    file << "    \"max_distance\": "         << esp.max_distance << "\n";
    file << "  },\n";

    // Misc
    file << "  \"misc\": {\n";
    file << "    \"crosshair\": "            << (misc.crosshair ? "true" : "false") << ",\n";
    file << "    \"crosshair_size\": "       << misc.crosshair_size << ",\n";
    file << "    \"crosshair_thickness\": "  << misc.crosshair_thickness << ",\n";
    file << "    \"fov_circle\": "           << (misc.fov_circle ? "true" : "false") << ",\n";
    file << "    \"watermark\": "            << (misc.watermark ? "true" : "false") << ",\n";
    file << "    \"fps_counter\": "          << (misc.fps_counter ? "true" : "false") << ",\n";
    file << "    \"menu_key\": "             << misc.menu_key << ",\n";
    file << "    \"panic_key\": "            << misc.panic_key << "\n";
    file << "  }\n";

    file << "}\n";
    file.close();

    std::cout << "[+] Config saved to " << path << std::endl;
    return true;
}

bool Config::Load(const char* path)
{
    std::ifstream file(path);
    if (!file.is_open()) return false;

    std::stringstream buffer;
    buffer << file.rdbuf();
    std::string json = buffer.str();
    file.close();

    // Minimal JSON parser — extracts key-value pairs
    // For production, use a real JSON library
    auto find_bool = [&](const std::string& key) -> bool {
        size_t pos = json.find("\"" + key + "\"");
        if (pos == std::string::npos) return false;
        pos = json.find(":", pos);
        if (pos == std::string::npos) return false;
        std::string val = json.substr(pos + 1, 10);
        return val.find("true") != std::string::npos;
    };

    auto find_int = [&](const std::string& key, int default_val) -> int {
        size_t pos = json.find("\"" + key + "\"");
        if (pos == std::string::npos) return default_val;
        pos = json.find(":", pos);
        if (pos == std::string::npos) return default_val;
        pos++;
        while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t')) pos++;
        return std::atoi(json.c_str() + pos);
    };

    auto find_float = [&](const std::string& key, float default_val) -> float {
        size_t pos = json.find("\"" + key + "\"");
        if (pos == std::string::npos) return default_val;
        pos = json.find(":", pos);
        if (pos == std::string::npos) return default_val;
        pos++;
        while (pos < json.size() && (json[pos] == ' ' || json[pos] == '\t')) pos++;
        return std::strtof(json.c_str() + pos, nullptr);
    };

    // Aimbot
    aimbot.enabled          = find_bool("enabled");
    aimbot.aim_key          = find_int("aim_key", VK_RBUTTON);
    aimbot.fov              = find_float("fov", 15.0f);
    aimbot.target_bone      = find_int("target_bone", 7);
    aimbot.target_lock      = find_bool("target_lock");
    aimbot.max_distance     = find_float("max_distance", 200.0f);
    aimbot.smoothing        = find_float("smoothing", 12.0f);
    aimbot.smooth_type      = find_int("smooth_type", 0);
    aimbot.curve_strength   = find_float("curve_strength", 0.6f);
    aimbot.jitter           = find_float("jitter", 0.15f);
    aimbot.sensitivity_scale= find_float("sensitivity_scale", 1.0f);
    aimbot.team_check       = find_bool("team_check");
    aimbot.dead_check       = find_bool("dead_check");
    aimbot.skip_dbno        = find_bool("skip_dbno");
    aimbot.visibility_check = find_bool("visibility_check");
    aimbot.trigger_bot      = find_bool("trigger_bot");
    aimbot.trigger_fov      = find_float("trigger_fov", 2.0f);
    aimbot.trigger_delay    = find_int("trigger_delay", 50);
    aimbot.recoil_comp      = find_bool("recoil_comp");
    aimbot.recoil_x         = find_float("recoil_x", 1.0f);
    aimbot.recoil_y         = find_float("recoil_y", 1.0f);

    // ESP
    esp.enabled             = find_bool("enabled");
    esp.box                 = find_bool("box");
    esp.box_type            = find_int("box_type", 1);
    esp.box_thickness       = find_float("box_thickness", 1.5f);
    esp.box_outline         = find_bool("box_outline");
    esp.health_bar          = find_bool("health_bar");
    esp.health_text         = find_bool("health_text");
    esp.skeleton            = find_bool("skeleton");
    esp.skeleton_thickness  = find_float("skeleton_thickness", 1.0f);
    esp.name                = find_bool("name");
    esp.distance            = find_bool("distance");
    esp.head_marker         = find_bool("head_marker");
    esp.head_type           = find_int("head_type", 1);
    esp.head_radius         = find_float("head_radius", 4.0f);
    esp.snapline            = find_bool("snapline");
    esp.snapline_pos        = find_int("snapline_pos", 0);
    esp.snapline_thickness  = find_float("snapline_thickness", 1.0f);
    esp.team_check          = find_bool("team_check");
    esp.dead_check          = find_bool("dead_check");
    esp.visibility_color    = find_bool("visibility_color");
    esp.max_distance        = find_float("max_distance", 0.0f);

    // Misc
    misc.crosshair          = find_bool("crosshair");
    misc.crosshair_size     = find_int("crosshair_size", 5);
    misc.crosshair_thickness= find_float("crosshair_thickness", 1.0f);
    misc.fov_circle         = find_bool("fov_circle");
    misc.watermark          = find_bool("watermark");
    misc.fps_counter        = find_bool("fps_counter");
    misc.menu_key           = find_int("menu_key", VK_INSERT);
    misc.panic_key          = find_int("panic_key", VK_END);

    return true;
}
