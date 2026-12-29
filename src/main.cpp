#include "main.h"
#include "downloader.h"
#include "getAppDataPath.h"
#include "getCaBundlePath.h"
#include "SlidingStackedWidget.h"

using namespace std;
using namespace filesystem;
using namespace Qt;
using namespace cpr;
using namespace nlohmann;
using namespace elz;

const string appDataPath = getAppDataPath() + "/PopU27/27Launcher";

const string currentLauncherVersion = "0.2";

// Updates the launcher
int updateApp(string url, string fileName, function<void(size_t, size_t)> progressCallback, bool zipped = false)
{
    cout << "Updating app..." << endl;
    try
    {
        downloadAppUpdate(url, appDataPath + "/downloads", fileName, progressCallback);
        if (zipped)
        {
            extractZip(appDataPath + "/downloads/" + fileName, appDataPath + "/games/Jack-of-All-Trades/");
        }
        return 0;
    }
    catch(const exception& e)
    {
        cerr << e.what() << '\n';
        return 1;
    }
}

bool isNewReleaseAvailable(const string& repo, const string& currentVersion) {
    string url = "https://api.github.com/repos/PopU27/" + repo + "/releases/latest";

    Response r = Get(
        Url{url},
        Header{
            {"User-Agent", "27Launcher"},
            {"Accept", "application/vnd.github+json"},
        },
        Ssl(ssl::CaInfo{getCaBundlePath()}),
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
    const string joatUpdateUrl = "https://github.com/PopU27/Jack-of-All-Trades/releases/latest/download/JackOfAllTrades.zip";
    const string launcherUpdateUrl = "https://github.com/PopU27/27Launcher/releases/latest/download/27LauncherSetup.exe";
    bool joatIsDownloaded;

    // Remove all files in downloads (these are temp and just taking up space)
    if (exists(appDataPath + "/downloads") || is_directory(appDataPath + "/downloads")) {
        for (const auto& entry : directory_iterator(appDataPath + "/downloads")) {
            remove_all(entry.path());
        }   
    }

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

    // --- TITLE PAGE ---
    QWidget *titlePage = new QWidget();
    QVBoxLayout *titleLayout = new QVBoxLayout(titlePage);

    QLabel *title = new QLabel("27Launcher", titlePage);
    setUpWidget(title, titleLayout, 150, 50, 20);

    QPushButton *joatButton = new QPushButton("Jack of All Trades", titlePage);
    setUpWidget(joatButton, titleLayout);

    QPushButton *update = new QPushButton("Update", titlePage);
    update->setEnabled(isNewReleaseAvailable("27Launcher", currentLauncherVersion));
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
                }, QueuedConnection);
            };

            int downloadResult = updateApp(launcherUpdateUrl, "27LauncherSetup.exe", onProgressChange, false);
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
                quit->setEnabled(true);
            }, QueuedConnection);
        });
    });

    QObject::connect(quit, &QPushButton::clicked, &mainWindow, &QWidget::close);

    // --- Update page ---
    updateProgressBar->setRange(0, 100);
    updateProgressBar->setValue(45);
    setUpWidget(updateProgressBar, updateLayout, 500);
    stackedWidget->addWidget(updatePage);

    // --- Jack of All Trades page ---
    path joatPath = path(appDataPath) / "games" / "Jack-of-All-Trades" / "Builds" / "JackOfAllTrades.exe";
    joatIsDownloaded = exists(joatPath);
    cout << exists(joatPath) << endl;


    QWidget *joatPage = new QWidget(stackedWidget);
    QVBoxLayout * joatLayout = new QVBoxLayout(joatPage);

    QLabel *joatTitle = new QLabel("Jack of All Trades", joatPage);
    setUpWidget(joatTitle, joatLayout, 300, 50, 20);

    QPushButton *playJoat = new QPushButton("Play", joatPage);
    playJoat->setEnabled(joatIsDownloaded);
    setUpWidget(playJoat, joatLayout);

    QPushButton *updateJoat = new QPushButton(joatIsDownloaded ? "Update" : "Download", joatPage);
    //updateJoat->setEnabled(isNewReleaseAvailable("Jack-of-All-Trades", currentJoatVersion));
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

            QProcess *process = new QProcess(playJoat);
            process->setWorkingDirectory(QString::fromStdString(targetPath.parent_path().string()));

            QObject::connect(process, &QProcess::finished, playJoat, [=](int exitCode, QProcess::ExitStatus exitStatus) {
                updateJoat->setEnabled(true);
                playJoat->setEnabled(true);
                process->deleteLater();
            });

            QObject::connect(process, &QProcess::errorOccurred, playJoat, [=](QProcess::ProcessError error) {
                cerr << "Failed to start game: " << process->errorString().toStdString() << endl;
                updateJoat->setEnabled(true);
                playJoat->setEnabled(true);
                process->deleteLater();
            });

            process->start(QString::fromStdString(targetPath.string()));
        } else {
            cerr << targetPath << " does not exist!" << endl;
        }
    });

    QObject::connect(updateJoat, &QPushButton::clicked, [=]() {
        updateJoat->setEnabled(false);
        playJoat->setEnabled(false);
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

            int downloadResult = updateApp(joatUpdateUrl, "JackOfAllTrades.zip", onProgressChange, true);

            QMetaObject::invokeMethod(updateJoat, [=]() {
                stackedWidget->slideToWidget(0, SlidingStackedWidget::RightToLeft);
                playJoat->setEnabled(true);
                quit->setEnabled(true);
            }, QueuedConnection);
        });
    });

    QObject::connect(backButtonJoat, &QPushButton::clicked, [=]() {
        stackedWidget->slideToWidget(0, SlidingStackedWidget::RightToLeft);
    });

    mainWindow.show();

    return app.exec();
}