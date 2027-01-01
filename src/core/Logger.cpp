#include "core/Logger.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QMessageLogContext>
#include <QStringList>
#include <cstdio>

Logger& Logger::instance()
{
    static Logger logger;
    return logger;
}

Logger::~Logger()
{
    closeFile();
}

bool Logger::init(const QString& logDir, const QString& fileName, Level minLevel, int maxBytes)
{
    QMutexLocker locker(&m_mutex);
    closeFile();

    m_lastError.clear();
    m_minLevel = minLevel;
    m_maxBytes = maxBytes > 0 ? maxBytes : 10 * 1024 * 1024;

    const QString dir = logDir.isEmpty() ? QString("logs") : logDir;
    const QString name = fileName.isEmpty() ? QString("blacklands.log") : fileName;
    if (!QDir().mkpath(dir)) {
        m_lastError = QString("Cannot create log directory: %1").arg(QDir(dir).absolutePath());
        return false;
    }

    m_path = QDir(dir).absoluteFilePath(name);
    if (QFileInfo::exists(m_path) && QFileInfo(m_path).size() >= m_maxBytes) {
        // Rotate before the first write of this session.
        QFile oldFile(m_path);
        if (oldFile.open(QIODevice::ReadOnly)) {
            const QString backup = m_path + ".1";
            QFile::remove(backup);
            oldFile.close();
            if (!QFile::rename(m_path, backup))
                m_lastError = QString("Could not rotate log file: %1").arg(m_path);
        }
    }

    m_file.setFileName(m_path);
    if (!m_file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        m_lastError = QString("Cannot open log file: %1 (%2)").arg(m_path, m_file.errorString());
        m_initialized = false;
        return false;
    }

    m_initialized = true;
    if (!m_handlerInstalled) {
        qInstallMessageHandler(&Logger::messageHandler);
        m_handlerInstalled = true;
    }

    writeLineLocked(QString("%1 [INFO] [logger] Initialized: %2 (level=%3, max=%4 bytes)")
                        .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz"),
                             m_path,
                             levelName(minLevel),
                             QString::number(m_maxBytes)));
    return true;
}

void Logger::shutdown()
{
    QMutexLocker locker(&m_mutex);
    closeFile();
}

void Logger::closeFile()
{
    if (m_file.isOpen())
        m_file.close();
    m_initialized = false;
}

bool Logger::isOpen()
{
    QMutexLocker locker(&m_mutex);
    return m_initialized && m_file.isOpen();
}

void Logger::setMinLevel(Level level)
{
    QMutexLocker locker(&m_mutex);
    m_minLevel = level;
}

QString Logger::levelName(Level level)
{
    // static helper used by init(); the non-const overload is used elsewhere.
    static const struct { Level level; const char* name; } table[] = {
        {Level::Debug, "DEBUG"},
        {Level::Info, "INFO"},
        {Level::Warning, "WARNING"},
        {Level::Error, "ERROR"},
        {Level::Off, "OFF"},
    };
    for (const auto& entry : table)
        if (entry.level == level)
            return QString::fromLatin1(entry.name);
    return QStringLiteral("DEBUG");
}

void Logger::log(Level level, const QString& message, const QString& context)
{
    QMutexLocker locker(&m_mutex);
    if (!m_initialized || level < m_minLevel)
        return;
    writeLocked(level, message, context);
}

void Logger::writeLocked(Level level, const QString& message, const QString& context)
{
    if (level < m_minLevel)
        return;

    const QString line = QStringLiteral("%1 [%2]%3 %4")
        .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz"),
             levelName(level),
             context.isEmpty() ? QString() : QStringLiteral(" [%1]").arg(context),
             message);
    writeLineLocked(line);
}

void Logger::writeLineLocked(const QString& line)
{
    if (!m_initialized || !m_file.isOpen()) {
        // Last-resort fallback; never recurse into the Qt handler.
        std::fprintf(stderr, "%s\n", qPrintable(line));
        return;
    }

    if (QFileInfo::exists(m_path) && QFileInfo(m_path).size() >= m_maxBytes)
        rotateLocked();

    m_file.write(line.toUtf8());
    m_file.write("\n");
    m_file.flush();
}

void Logger::rotateLocked()
{
    const QString backup = m_path + ".1";
    m_file.close();
    QFile::remove(backup);
    if (!QFile::rename(m_path, backup)) {
        m_lastError = QString("Could not rotate log file: %1").arg(m_path);
        m_file.setFileName(m_path);
        if (!m_file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
            m_initialized = false;
        return;
    }
    m_file.setFileName(m_path);
    if (!m_file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        m_lastError = QString("Cannot reopen log file after rotation: %1").arg(m_path);
        m_initialized = false;
        return;
    }
    writeLineLocked(QStringLiteral("%1 [INFO] [logger] Rotated log to %2")
                        .arg(QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss.zzz"),
                             backup));
}

void Logger::logEcs(std::uint64_t entity, const QString& component, const QString& message,
                   Level level, const QString& system)
{
    const QString context = QStringLiteral("ECS entity=%1 component=%2 system=%3")
        .arg(entity)
        .arg(component)
        .arg(system.isEmpty() ? QStringLiteral("-") : system);
    log(level, message, context);
}

void Logger::messageHandler(QtMsgType type, const QMessageLogContext& context, const QString& message)
{
    Level level = Level::Info;
    switch (type) {
    case QtDebugMsg: level = Level::Debug; break;
    case QtInfoMsg: level = Level::Info; break;
    case QtWarningMsg: level = Level::Warning; break;
    case QtCriticalMsg:
    case QtFatalMsg: level = Level::Error; break;
    default: level = Level::Info; break;
    }

    QString source;
    if (context.file && *context.file)
        source = QStringLiteral("%1:%2").arg(QString::fromUtf8(context.file),
                                             QString::number(context.line));
    if (context.function && *context.function)
        source += QStringLiteral(" ") + QString::fromUtf8(context.function);
    if (!source.isEmpty())
        source = QStringLiteral("source ") + source;

    instance().log(level, message, source);
}
