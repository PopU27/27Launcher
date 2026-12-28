#include "main.h"
#include "downloader.h"
#include "getAppDataPath.h"
#include "SlidingStackedWidget.h"

using namespace std;
using namespace filesystem;
using namespace Qt;
using namespace cpr;
using namespace nlohmann;

const string appDataPath = getAppDataPath() + "\\PopU27\\27Launcher\\";

const string currentVersion = "0.2.0";

// Updates the launcher
int updateLauncher(string url, function<void(size_t, size_t)> progressCallback)
{
    cout << "Updating app..." << endl;
    try
    {
        downloadAppUpdate(url, appDataPath + "\\downloads", progressCallback);
        return 0;
    }
    catch(const exception& e)
    {
        cerr << e.what() << '\n';
        return 1;
    }
}

bool isNewReleaseAvailable(const string& repo) {
    string url = "https://api.github.com/repos/PopU27/" + repo + "/releases/latest";

    Response r = Get(
        Url{url},
        Header{
            {"User-Agent", "27Launcher"},
            {"Accept", "application/vnd.github+json"}
        },
        Timeout{5000}
    );

    if (r.status_code != 200) {
        cerr << "Failed to check for updates. HTTP Status: " << r.status_code << "\n";
        return false;
    }

    try {
        json releaseData = json::parse(r.text);
        string latestTag = releaseData["tag_name"];

        if (latestTag != currentVersion) {
            cout << "New release available: " << latestTag << "\n";
            return true;
        }
    } catch (const json::exception& e) {
        std::cerr << "JSON parsing error: " << e.what() << "\n";
    }

    return false;
}

// Downloads .zip file from url and saves to the dir
void updateGame(string url, string name, function<void(size_t, size_t)> progressCallback)
{
    string fullPath = appDataPath + "games\\" + name;

    try {
        downloadLatestZip(url, fullPath + ".zip", progressCallback);
    } catch(const exception& e) {
        cerr << "Error downloading update" << endl;
        return;
    }

    cout << "Extracting..." << endl;
    try {
        elz::extractZip(fullPath + ".zip", appDataPath + "games\\" + name);
    } catch(const exception& e) {
        cerr << "Error extracting file: " << e.what() << endl;
        return;
    }

    cout << "Update complete" << endl;
}

// Helper to make widgets easier
void setUpWidget(QWidget *widget, QLayout *layout, float width = 150, float height = 50, int fontSize = 12, Alignment alignment = AlignCenter)
{
    // Set size
    widget->setFixedSize(QSize(width, height));

    // Align the text on labels to be centered
    if (QLabel *label = qobject_cast<QLabel*>(widget)) {
        label->setAlignment(AlignCenter);
    }

    // Font size
    QFont font = widget->font();
    font.setPointSize(fontSize);
    widget->setFont(font);

    // Add widget and set alignment
    layout->addWidget(widget);
    layout->setAlignment(widget, alignment);
}

int main(int argc, char *argv[])
{
    const string joatApiUrl = "https://api.github.com/repos/PopU27/Jack-of-All-Trades/contents/Builds/Windows/Latest";
    const string launcherUpdateUrl = "https://github.com/PopU27/27Launcher/releases/latest/download/27LauncherSetup.exe";

    string currentVersion = "v1.0.0";

    QApplication app(argc, argv);

    QWidget mainWindow;

    // Keeps settings from last session
    QSettings settings("PopU27", "27Launcher");
    settings.beginGroup("MainWindow");
    if (settings.contains("geometry")) {
        mainWindow.restoreGeometry(settings.value("geometry").toByteArray());
    }
    settings.endGroup();

    // Stores settings
    QObject::connect(&app, &QApplication::aboutToQuit, [&mainWindow]() {
        QSettings settings("PopU27", "27Launcher");
        settings.beginGroup("MainWindow");
        settings.setValue("geometry", mainWindow.saveGeometry());
        settings.endGroup();
    });

    // Set up the stacked widget
    auto *mainLayout = new QVBoxLayout(&mainWindow);
    auto *stackedWidget = new SlidingStackedWidget(&mainWindow);
    stackedWidget->setSpeed(350);
    stackedWidget->setEasingCurve(QEasingCurve::OutCubic);

    mainLayout->addWidget(stackedWidget);

    // Set up updateProggressBar to be used everywhere
    QWidget *updatePage = new QWidget(stackedWidget);
    QVBoxLayout * updateLayout = new QVBoxLayout(updatePage);

    QProgressBar *updateProgressBar = new QProgressBar(updatePage);
    updateProgressBar->setRange(0, 100);
    updateProgressBar->setValue(45);
    setUpWidget(updateProgressBar, updateLayout, 500);

    // --- TITLE PAGE ---
    QWidget *titlePage = new QWidget();
    QVBoxLayout *titleLayout = new QVBoxLayout(titlePage);

    QLabel *title = new QLabel("27Launcher", titlePage);
    setUpWidget(title, titleLayout, 150, 50, 20);

    QPushButton *joatButton = new QPushButton("Jack of All Trades", titlePage);
    setUpWidget(joatButton, titleLayout);

    QPushButton *update = new QPushButton("Update", titlePage);
    update->setEnabled(isNewReleaseAvailable("27Launcher"));
    setUpWidget(update, titleLayout);

    QPushButton *quit = new QPushButton("Quit", titlePage);
    setUpWidget(quit, titleLayout);

    titleLayout->addStretch(1);

    stackedWidget->addWidget(titlePage);
    stackedWidget->setCurrentWidget(titlePage);

    QObject::connect(joatButton, &QPushButton::clicked, [stackedWidget]() {
        stackedWidget->slideToWidget(2, SlidingStackedWidget::LeftToRight);
    });

    QObject::connect(update, &QPushButton::clicked, [=]() {
        update->setEnabled(false);
        quit->setEnabled(false);

        updateProgressBar->setValue(0);
        stackedWidget->slideToWidget(1, SlidingStackedWidget::LeftToRight);

        QThreadPool::globalInstance()->start([=]() {
            auto onProgressChange = [=](size_t downloaded, size_t total) {
                int percentage = static_cast<int>((downloaded * 100) / total);

                QMetaObject::invokeMethod(updateProgressBar, [=]() {
                        updateProgressBar->setValue(percentage);
                }, Qt::QueuedConnection);
            };

            int downloadResult = updateLauncher(launcherUpdateUrl, onProgressChange);

            path targetPath = path(appDataPath) / "downloads" / "27LauncherSetup.exe";

            if (downloadResult == 0 && exists(targetPath)) {
                QThreadPool::globalInstance()->start([=]() {
                    system(targetPath.string().c_str());
                });
            } else {
                cerr << targetPath << " does not exist!" << endl;
            }

            QCoreApplication::quit();

            QMetaObject::invokeMethod(update, [=]() {
                stackedWidget->slideToWidget(0, SlidingStackedWidget::RightToLeft);
                update->setEnabled(true);
                quit->setEnabled(true);
            }, QueuedConnection);
        });
    });

    QObject::connect(quit, &QPushButton::clicked, &mainWindow, &QWidget::close);

    // --- Update page ---
    stackedWidget->addWidget(updatePage);

    // --- Jack of All Trades page ---
    QWidget *joatPage = new QWidget(stackedWidget);
    QVBoxLayout * joatLayout = new QVBoxLayout(joatPage);

    QLabel *joatTitle = new QLabel("Jack of All Trades", joatPage);
    setUpWidget(joatTitle, joatLayout, 300, 50, 20);

    QPushButton *playJoat = new QPushButton("Play", joatPage);
    setUpWidget(playJoat, joatLayout);

    QPushButton *updateJoat = new QPushButton("Update", joatPage);
    setUpWidget(updateJoat, joatLayout);

    QPushButton *backButtonJoat = new QPushButton("Home", joatPage);
    setUpWidget(backButtonJoat, joatLayout);

    joatLayout->addStretch(1);

    stackedWidget->addWidget(joatPage);

    QObject::connect(playJoat, &QPushButton::clicked, [=]() {
        path targetPath = path(appDataPath) / "games" / "Jack-of-All-Trades" / "Builds" / "JackOfAllTrades.exe";

        if (exists(targetPath)) {
            updateJoat->setEnabled(false);
            playJoat->setEnabled(false);

            QThreadPool::globalInstance()->start([=]() {
                
                int result = system(targetPath.string().c_str());

                QMetaObject::invokeMethod(playJoat, [=]() {
                    updateJoat->setEnabled(true);
                    playJoat->setEnabled(true);
                }, QueuedConnection);
            });
        } else {
            cerr << targetPath << " does not exist!" << endl;
        }
        
    });

    QObject::connect(updateJoat, &QPushButton::clicked, [=]() {
        updateJoat->setEnabled(false);
        playJoat->setEnabled(false);

        updateProgressBar->setValue(0);
        stackedWidget->slideToWidget(1, SlidingStackedWidget::LeftToRight);

        QThreadPool::globalInstance()->start([=]() {
            auto onProgressChange = [=](size_t downloaded, size_t total) {
                int percentage = static_cast<int>((downloaded * 100) / total);

                QMetaObject::invokeMethod(updateProgressBar, [=]() {
                        updateProgressBar->setValue(percentage);
                }, Qt::QueuedConnection);
            };

            updateGame(joatApiUrl, "Jack-of-All-Trades", onProgressChange);

            QMetaObject::invokeMethod(updateJoat, [=]() {
                stackedWidget->slideToWidget(2, SlidingStackedWidget::RightToLeft);
                updateJoat->setEnabled(true);
                playJoat->setEnabled(true);
            }, QueuedConnection);
        });
    });

    QObject::connect(backButtonJoat, &QPushButton::clicked, [=]() {
        stackedWidget->slideToWidget(0, SlidingStackedWidget::RightToLeft);
    });

    mainWindow.show();

    return app.exec();
}