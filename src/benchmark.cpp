// SPDX-License-Identifier: GPL-3.0-or-later
#include "benchmark.h"
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QElapsedTimer>
#include <QRegularExpression>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/ioctl.h>
#include <linux/fs.h>
#include <cstdlib>
#include <cerrno>
namespace dh {
static QString small(const QString &p){QFile f(p);return f.open(QIODevice::ReadOnly)?QString::fromUtf8(f.read(8192)).trimmed():QString();}
static QString stamp(const QString &node){
    QString sys="/sys/block/"+QFileInfo(node).fileName(),canonical=QFileInfo(sys).canonicalFilePath();
    return canonical+"|"+small(sys+"/dev")+"|"+small(sys+"/diskseq")+"|"+small(sys+"/device/wwid")+"|"+small(sys+"/wwid")+"|"+small(sys+"/device/serial")+"|"+canonical;
}
int benchmarkWorker(const QString &node,const QString &expected) {
    auto finish=[](QJsonObject o){QFile output;output.open(stdout,QIODevice::WriteOnly);output.write(QJsonDocument(o).toJson(QJsonDocument::Compact));output.flush();return 0;};
    auto error=[&](const char *s){return finish({{"error",QString::fromUtf8(s)}});};
    if(geteuid()!=0 || !QRegularExpression("^/dev/(sd[a-z]+|hd[a-z]+|nvme[0-9]+n[0-9]+)$").match(node).hasMatch() || stamp(node)!=expected)return error("Device disconnected or replaced; rescan required");
    // O_DIRECT bypasses the Linux page cache; no write or cache-flush command.
    int fd=::open(node.toLocal8Bit().constData(),O_RDONLY|O_DIRECT|O_NOFOLLOW|O_CLOEXEC);
    if(fd<0)return error("Direct reading is not supported or device access failed");
    struct Guard{int fd;~Guard(){::close(fd);}}guard{fd};
    struct stat st{};quint64 size=0;
    if(fstat(fd,&st) || !S_ISBLK(st.st_mode) || ioctl(fd,BLKGETSIZE64,&size) || stamp(node)!=expected)return error("Device disconnected or replaced; rescan required");
    const size_t chunk=4*1024*1024;void *buffer=nullptr;
    if(posix_memalign(&buffer,4096,chunk)!=0)return error("Unable to allocate read buffer");
    struct Buffer{void *p;~Buffer(){free(p);}}memory{buffer};
    quint64 limit=qMin(size,quint64(4)*1024*1024*1024);limit-=limit%4096;
    if(!limit)return error("Device is too small for a speed test");
    QElapsedTimer timer;timer.start();quint64 bytes=0;
    while(bytes<limit && timer.elapsed()<12000){
        size_t wanted=size_t(qMin(quint64(chunk),limit-bytes));
        ssize_t count=pread(fd,buffer,wanted,off_t(bytes));
        if(count<0 && errno==EINTR)continue;
        if(count<=0 || size_t(count)!=wanted)return error("Read error during speed test; result discarded");
        bytes+=quint64(count);
    }
    if(stamp(node)!=expected)return error("Device disconnected or replaced; rescan required");
    const double seconds=timer.nsecsElapsed()/1e9;
    if(seconds<=0)return error("Speed measurement failed");
    return finish({{"bytes",QString::number(bytes)},{"seconds",seconds},{"read_mb_s",bytes/seconds/1e6},{"direct_io",true}});
}
}
