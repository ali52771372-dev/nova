// Backend side of a Caspian app in C++ (needs only Qt Core).
//
//   int main() {
//       caspian::Backend b;
//       b.method("add", [](const QJsonArray &a) { return a[0].toDouble() + a[1].toDouble(); });
//       return b.run();
//   }
#pragma once
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QString>
#include <functional>
#include <iostream>
#include <map>
#include <stdexcept>
#include <string>

namespace caspian {

class Backend
{
public:
    using Method = std::function<QJsonValue(const QJsonArray &)>;
    void method(const QString &name, Method fn) { m_methods[name] = std::move(fn); }
    static void send(const QJsonObject &o)
    {
        std::cout << QJsonDocument(o).toJson(QJsonDocument::Compact).toStdString() << std::endl;
    }
    static void emitEvent(const QString &name, const QJsonValue &data)
    {
        send({{"event", name}, {"data", data}});
    }
    int run()
    {
        std::string line;
        while (std::getline(std::cin, line)) {
            const QJsonObject msg = QJsonDocument::fromJson(QByteArray::fromStdString(line)).object();
            const QJsonValue id = msg.value("id");
            const auto it = m_methods.find(msg.value("method").toString());
            if (it == m_methods.end()) {
                send({{"id", id}, {"error", "no such method"}});
                continue;
            }
            try {
                send({{"id", id}, {"result", it->second(msg.value("args").toArray())}});
            } catch (const std::exception &e) {
                send({{"id", id}, {"error", e.what()}});
            }
        }
        return 0;
    }
private:
    std::map<QString, Method> m_methods;
};

} // namespace caspian
