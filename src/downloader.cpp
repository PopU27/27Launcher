#include "downloader.h"
#include "getAppDataPath.h"
#include "getCaBundlePath.h"

using namespace std;
using namespace cpr;
using namespace filesystem;
using namespace nlohmann;

int downloadAppUpdate(const string& url, const string& dir, const string& fileName, function<void(size_t, size_t)> progressCallback)
{
    path targetDir(dir);
    if (targetDir.has_parent_path()) {
        create_directories(targetDir.parent_path());
    }

    path urlPath(url);
    path filePath = targetDir / fileName;
    create_directories(filePath.parent_path());
    
    ofstream file(filePath, ios::binary);
    if (!file.is_open()) {
        cerr << "Failed to create target file at: " << filePath << endl;
        return 1;
    }

    cout << "Downloading update from: " << url << endl;

    Response downloadResponse = Get(
        Url{url},
        Redirect{true},
        Ssl(ssl::CaInfo{getCaBundlePath()}),
        WriteCallback{[&file](const string_view data, intptr_t userdata) -> bool {
            file.write(data.data(), data.size());
            return true;
        }},

        ProgressCallback{[progressCallback](cpr_off_t downloadTotal, cpr_off_t downloadNow, 
                                           cpr_off_t uploadTotal, cpr_off_t uploadNow, 
                                           intptr_t userdata) -> bool {
            if (progressCallback && downloadTotal > 0) {
                progressCallback(static_cast<size_t>(downloadNow), static_cast<size_t>(downloadTotal));
            }
            return true; 
        }}
    );

    file.close();

    if (downloadResponse.status_code == 200) {
        cout << "Download complete: " << dir << endl;
        return 0;
    } else {
        cerr << "Download failed! HTTP Status: " << downloadResponse.status_code << endl;
        remove(filePath);
        return 1;
    }
}