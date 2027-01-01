#pragma once

#include <QFile>
#include <QMutex>
#include <QString>
#include <QtLogging>

#include <cstdint>

// Central file logger for the game and its ECS systems.
//
// The Qt message handler is installed by init(), so qDebug/qInfo/qWarning/
// qCritical output is routed here instead of the terminal. ECS code can use
// logEcs() to attach entity/component/system context to a line.
class Logger {
public:
    enum class Level : int {
        Debug = 0,
        Info = 1,
        Warning = 2,
        Error = 3,
        Off = 4
    };

    static Logger& instance();

    // Opens logs/<fileName> under logDir (defaults to ./logs). If the current
    // file exceeds maxBytes, it is rotated to <fileName>.1. Returns false and
    // sets lastError() if the directory/file cannot be opened; Qt output then
    // falls back to stderr.
    bool init(const QString& logDir = QString("logs"),
              const QString& fileName = QString("blacklands.log"),
              Level minLevel = Level::Debug,
              int maxBytes = 10 * 1024 * 1024);

    void shutdown();
    void setMinLevel(Level level);
    Level minLevel() const { return m_minLevel; }
    QString filePath() const { return m_path; }
    QString lastError() const { return m_lastError; }
    static QString levelName(Level level);
    bool isOpen();

    void log(Level level, const QString& message, const QString& context = QString());
    void debug(const QString& message, const QString& context = QString()) { log(Level::Debug, message, context); }
    void info(const QString& message, const QString& context = QString()) { log(Level::Info, message, context); }
    void warning(const QString& message, const QString& context = QString()) { log(Level::Warning, message, context); }
    void critical(const QString& message, const QString& context = QString()) { log(Level::Error, message, context); }

    // ECS-oriented helper. entity is the domain entity id (for example
    // EconomyEntityId); component/system identify the ECS writer.
    void logEcs(std::uint64_t entity, const QString& component, const QString& message,
                Level level = Level::Debug, const QString& system = QString());

    // Qt message handler installed by init().
    static void messageHandler(QtMsgType type, const QMessageLogContext& context, const QString& message);

private:
    Logger() = default;
    ~Logger();
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    void writeLocked(Level level, const QString& message, const QString& context);
    void writeLineLocked(const QString& line);
    void rotateLocked();
    void closeFile();

    QFile m_file;
    QMutex m_mutex;
    Level m_minLevel = Level::Debug;
    int m_maxBytes = 10 * 1024 * 1024;
    bool m_initialized = false;
    bool m_handlerInstalled = false;
    QString m_path;
    QString m_lastError;
};
