/*
 * ExtraChain Console Client
 * Copyright (C) 2025 ExtraChain Foundation <official@extrachain.io>
 *
 * This library is free software; you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as published
 * by the Free Software Foundation; either version 3 of the License, or
 * (at your option) any later version.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with this library; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.
 */

#include "console/console_manager.h"

#include <QDir>
#include <QFile>
#include <QProcess>
#include <QRegularExpression>
#include <QTextStream>

#include "adapters/qt/actor_id_adapter.h"
#include "adapters/qt/logging_adapter.h"
#include "adapters/qt/utils_adapter.h"
#include "managers/thread_pool.h"
#include "dfs/dfs_controller.h"
#include "chain/actor_index.h"
#include "consensus/consensus_service.h"
#include "managers/extrachain_node.h"
#include "utils/exc_logs.h"
#include "network/network_manager.h"
#include "network/isocket_service.h"

#ifdef Q_OS_UNIX
    #include <unistd.h> // STDIN_FILENO
#endif
#ifdef Q_OS_WIN
    #include "Windows.h"
#endif

ConsoleManager::ConsoleManager(QObject *parent)
    : QObject(parent)
#ifdef Q_OS_UNIX
// , notifier(STDIN_FILENO, QSocketNotifier::Read)
// , notifierInput(stdin, QIODevice::ReadOnly)
#endif
{
    m_pushManager = new PushManager(nullptr, this);
}

ConsoleManager::~ConsoleManager() {
    eLog("[Console] Stop");
}

void ConsoleManager::commandReceiver(QString command) {
    command = command.simplified();
    eLog("[Console] Input: {}", command);

    // TODO: process coin request
    //    if (node->listenCoinRequest())
    //    {
    //        auto &requestQueue = node->requestCoinQueue();
    //        auto request = requestQueue.takeFirst();

    //        if (command == "y")
    //        {
    //            auto [receiver, amount, plsr] = request;
    //            node->sendCoinRequest(receiver, amount);
    //        }

    //        node->setListenCoinRequest(false);
    //        if (requestQueue.length() > 0)
    //        {
    //            request = requestQueue.takeFirst();
    //            auto [receiver, amount, plsr] = request;
    //            node->coinResponse(receiver, amount, plsr);
    //        }

    //        return;
    //    }

    if (command == "quit" || command == "exit") {
        eInfo("Exit...");
        qApp->quit();
    }

    if (command == "wipe") {
        Utils::wipeDataFiles();
        eInfo("Wiped and exit...");
        qApp->quit();
    }

    if (command == "logs on") {
        Logger::instance().set_debug(true);
        Logger::start_file("extrachain");
        eInfo("Logs enabled");
    }

    if (command == "logs off") {
        Logger::instance().set_debug(false);
        Logger::stop_file();
        eInfo("Logs disabled");
    }

    if (command.left(3) == "dir") {
        auto list = command.split(" ");
        if (list.length() == 2) {
            QString program = list[1].simplified();

            if (!program.isEmpty()) {
                QProcess::execute(program, { QDir::currentPath() });
                return;
            }
        }

#if defined(Q_OS_LINUX)
        QProcess::execute("xdg-open", { QDir::currentPath() });
#elif defined(Q_OS_WIN)
        QProcess::execute("explorer.exe", { QDir::currentPath().replace("/", "\\") });
#elif defined(Q_OS_MAC)
        QProcess::execute("open", { QDir::currentPath() });
#else
        eInfo("Command \"dir\" not implemented for this platform");
#endif
    }

    if (command.left(6) == "transaction") {
        eLog("[Console] 'transaction' command");
        auto    mainActorId = node->account_controller()->system_actor().id();
        ActorId firstId     = node->actor_index()->network_id();

        QStringList sendtx = command.split(" ");
        if (sendtx.length() == 3) {
            QByteArray     toId   = sendtx[1].toUtf8();
            BigNumberFloat amount = BigNumberFloat(sendtx[2].toStdString());
            eLog("transaction {} {}", toId, amount.to_string());

            ActorId receiver(toId.toStdString());

            // BigNumberFloat amount(toAmount.toStdString());
            if (toId == "burn") {
                receiver = ActorId();
            }

            Transaction tx;
            tx.set_sender(mainActorId);
            tx.set_receiver(receiver);
            tx.set_amount(amount);
            // createTransaction
            const auto result = node->send_transaction(tx, node->account_controller()->system_actor());
            if (!result.has_value()) {
                eInfo("Transaction failed: {}", Utils::enum_value_name_value(result.error()));
            }

            //            if (mainActorId != firstId)
            //            node->createTransaction(receiver, BigNumberFloat(10), ActorId());
            //            else
            //                node->createTransactionFrom(firstId, receiver, BigNumberFloat(10), ActorId());
        }
    }

    if (command == "cn count" || command == "connections count") {
        eInfo("Connections: {}", node->network()->connections()->size());
    }

    if (command == "cn list" || command == "connections list") {
        auto connections = *node->network()->connections();

        if (connections->size() > 0) {
            eInfo("Connections:");
            std::for_each(connections->begin(), connections->end(), [](auto &el) {
                eInfo("{} {} {} {} {} {}",
                      el->ip(),
                      el->port(),
                      el->server_port(),
                      el->is_active(),
                      el->protocol_string(),
                      el->identifier());
            });
        } else {
            eInfo("No connections");
        }
        eInfo("-----------");
    }

    if (command.left(7) == "connect") {
        auto list = command.split(" ");
        if (list.length() != 3 && list.length() != 4)
            return;

        QString ip = list[2];
        if (ip == "local")
            ip = ExtraChain::Qt::local_ip().ip().toString();
        QString protocol = list[1];

        if (ExtraChain::Qt::valid_ip(ip) && (protocol == "udp" || protocol == "ws")) {
            auto networkProtocol = Network::Protocol::WebSocket;
            if (list.length() == 4) {
                bool          port_ok = false;
                const quint16 port    = list[3].toUShort(&port_ok);
                if (!port_ok || port == 0 || protocol != "ws") {
                    eInfo("Invalid connect port");
                    return;
                }
                qInfo().noquote() << "Connect to" << ip << protocol << port;
                QMetaObject::invokeMethod(
                    node->network(),
                    [network = node->network(), ip, port]() {
                        network->connect_to_endpoint(ip, port);
                    },
                    Qt::QueuedConnection);
            } else {
                qInfo().noquote() << "Connect to" << ip << protocol;
                node->network()->connect_to_node(ip, networkProtocol);
            }
        } else {
            eInfo("Invalid connect input");
        }
    }

    if (command.left(7) == "wallet ") {
        auto list = command.split(" ");
        if (list.length() > 1) {
            if (list[1] == "new") {
                auto actor = node->account_controller()->create_wallet();
                eInfo("Wallet created: {}", actor.id());
            }

            if (list[1] == "list") {
                eInfo("Wallets:");
                auto actors = node->account_controller()->accounts();
                auto mainId = node->account_controller()->system_actor().id();
                eInfo("User {}", mainId);
                for (const auto &actor : actors) {
                    if (actor.id() != node->account_controller()->system_actor().id()) {
                        eInfo("Wallet {}", actor.id());
                    }
                }
            }

            if (list[1] == "balance" || list[1] == "check_balance") {
                // const auto actors = node->actorIndex()->allActors();
                // for (int i = 0; i < actors.size(); i++) {
                //     const auto balance =
                //         node->blockchain()->calculate_actor_balance(ActorId(actors[i]), ActorId());
                //     eInfo("[Actor: {}, balance: ", actors[i], balance);
                // }
            }
        }
    }

    // The system account of the node enters or leaves the participants by its own requests (REST:
    // /stake/deposit, /stake/exit, /stake/status).
    if (command.left(6) == "stake ") {
        const auto list      = command.split(" ");
        auto      *consensus = node->consensus();
        if (consensus == nullptr || !consensus->requires_intent_v2()) {
            eInfo("[Stake] Shadow finality is not active");
            return;
        }
        const auto report = [](const char *request, const auto &submitted) {
            if (submitted.has_value())
                eInfo("[Stake] {} sent, intent {}", request, submitted.value());
            else
                eInfo("[Stake] {} refused: {}", request, Utils::enum_value_name_value(submitted.error()));
        };
        if (list.size() == 3 && list[1] == "deposit") {
            report("Deposit", consensus->submit_stake_deposit(list[2].toStdString()));
        } else if (list.size() == 2 && list[1] == "exit") {
            report("Exit", consensus->submit_stake_exit());
        } else if (list.size() == 2 && list[1] == "status") {
            const auto stake = consensus->stake_status();
            if (!stake.has_value()) {
                eInfo("[Stake] No stake");
                return;
            }
            eInfo("[Stake] Validator {}: {} base units, {} ExC take part, release time {}, penalized {}",
                  stake->entry.record.validator_id,
                  stake->entry.units,
                  stake->coins,
                  stake->entry.release_time,
                  stake->entry.penalized);
            eInfo("[Stake] Storage: {} declared units, {} proven. Weight {} in epoch {}",
                  stake->entry.storage_units,
                  stake->proven_units,
                  stake->weight,
                  stake->epoch);
        } else {
            eInfo("[Stake] Use: stake deposit <amount in ExC> | stake exit | stake status");
        }
        return;
    }

    if (command.left(4) == "push") {
        command.replace(QRegularExpression("\\s+"), " ");
        QString actorId = command.mid(5, 40);
        // Notification notify { .time = 100, .type = Notification::NewPost, .data = actorId.toLatin1() + " " };
        // m_pushManager->pushNotification(actorId, notify);
    }

    if (command.left(8) == "dfs add ") {
        auto                  file = command.mid(8).toStdWString();
        std::filesystem::path filepath(file);
        eInfo("Adding file to DFS: {}", command.mid(8));

        auto actor_id = node->account_controller()->system_actor().id();
        auto result   = node->dfs()->store_file(actor_id,
                                              actor_id,
                                              file,
                                              "",
                                              filepath.filename().string(),
                                              Dfs::DataSecurity::Public);
        if (!result.has_value())
            return;

        if (!result.has_value()) {
            eInfo("Error: {}", result.error());
        }
    }

    if (command.left(8) == "dfs get ") {
        auto list = command.split(" ");
        if (list.size() < 4) {
            eInfo("List has less 2 parameters");
        } else {
            const std::string pathToNewFolder = list[2].toStdString();
            const std::string pathToDfsFile   = list[3].toStdString();
            if (pathToNewFolder.empty() || pathToDfsFile.empty()) {
                eLog("One or more parameters is empty. Please check in parameters.");
                return;
            }

            // if (list.size() == 5) {
            //     node->dfs()->exportFile(pathToNewFolder, pathToDfsFile, list[4].toStdString());
            // } else if (list.size() == 4) {
            //     node->dfs()->exportFile(pathToNewFolder, pathToDfsFile);
            // }
        }
    }

    if (command.left(6) == "export") {
        auto exported = node->export_profile();
        if (!exported.has_value()) {
            eInfo("Can't export, error: {}", exported.error());
            return;
        }
        QString fileName =
            QString("%1.extrachain")
                .arg(ExtraChain::QtCompat::to_qstring(node->account_controller()->system_actor().id()));
        QFile file(fileName);
        if (!file.open(QFile::WriteOnly)) {
            eInfo("Can't open {} for writing: {}", fileName, file.errorString());
            return;
        }
        const QByteArray data = QByteArray::fromStdString(*exported);
        if (file.write(data) == data.size())
            eInfo("Exported to {}", fileName);
        else
            eInfo("Can't write complete profile export to {}: {}", fileName, file.errorString());
        file.close();
    }

    if (command.left(16) == "list_user_files ") {
        auto userId = command.split(" ")[1];
        eInfo("show list user  {}  files", userId);
        std::filesystem::path actorFolderPath = DfsB::DFS_FOLDER + "/" + userId.toStdString();
        std::cout << "======================================================" << std::endl;

        for (const auto &entry : std::filesystem::recursive_directory_iterator(actorFolderPath)) {
            const auto fileName = entry.path().filename();
            if (fileName == "." || fileName == ".." || fileName == ".dir" || fileName == ".DS_Store")
                continue;

            if (!std::filesystem::is_directory(entry)) {
                const std::string filePath = actorFolderPath.string() + "/" + entry.path().filename().string();
                std::cout << entry.path() << std::endl;
            } else {
                std::cout << "------------------------------------------------------" << std::endl;
            }
        }
        std::cout << "======================================================" << std::endl;
    }
}

PushManager *ConsoleManager::pushManager() const {
    return m_pushManager;
}

void ConsoleManager::setExtraChainNode(ExtraChainNode *value) {
    node = value;
    m_pushManager->setAccController(value);

    // auto dfs = node->dfs();
    connect(node, &ExtraChainNode::pushNotification, m_pushManager, &PushManager::pushNotification);
    // connect(dfs, &Dfs::chatMessage, m_pushManager, &PushManager::chatMessage);
    // connect(dfs, &Dfs::fileAdded, m_pushManager, &PushManager::fileAdded);
    // connect(resolver, &ResolveManager::saveNotificationToken, this,
    // &ConsoleManager::saveNotificationToken);
}

void ConsoleManager::startInput() {
#ifdef Q_OS_WINDOWS
    DWORD consoleMode;
    bool  isInteractive = GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &consoleMode);
    if (!isInteractive) {
        eLog("[Console] Console is not interactive, command input is disabled");
        return;
    }

    // if (IsDebuggerPresent()) {
    //     eLog("[Console] Input off, because debugger mode");
    //     return;
    // }

    connect(&consoleInput, &ConsoleInput::input, this, &ConsoleManager::commandReceiver);
    ThreadPool::add_thread(&consoleInput);
#elif defined(Q_OS_UNIX)
    // connect(&notifier, &QSocketNotifier::activated, [this] {
    //     QString line = notifierInput.readLine();
    //     if (!line.isEmpty())
    //         commandReceiver(line);
    // });
#endif
}

void ConsoleManager::saveNotificationToken(QByteArray os, ActorId actorId, ActorId token) {
    m_pushManager->saveNotificationToken(os, actorId, token);
}

void ConsoleManager::dfsStart() {
    connect(node->dfs(), &DfsController::added, [](ActorId owner_id, Dfs::DirRow dirRow) {
        eLog("[Console/Dfs] Added for {}: {}", owner_id, dirRow);
    });
    connect(node->dfs(), &DfsController::uploaded, [](ActorId owner_id, Dfs::DirRow dirRow) {
        eLog("[Console/Dfs] Uploaded for {}: {}", owner_id, dirRow);
    });

    connect(node->dfs(), &DfsController::downloaded, [](ActorId owner_id, Dfs::DirRow dirRow) {
        eLog("[Console/Dfs] Downloaded for {}: {}", owner_id, dirRow);
    });

    connect(node->dfs(),
            &DfsController::downloadProgress,
            [](ActorId owner_id, std::string file_id, int progress) {
                // eInfo("[Console/DFS] Download progress: {}/{}: {}", owner_id, file_id, progress);
            });

    connect(node->dfs(), &DfsController::uploadProgress, [](ActorId owner_id, std::string file_id, int progress) {
        // eInfo("[Console/DFS] Upload progress: {}/{}: {}", owner_id, file_id, progress);
    });
}

QString ConsoleManager::getSomething(const QString &name) {
    QString something;

    qInfo().noquote().nospace() << "Enter " + name + ":";

    QTextStream cin(stdin);
    while (something.isEmpty()) {
        something = cin.readLine();

        if (something.indexOf(" ") != -1) {
            eInfo("Please enter without spaces");
            something = "";
            continue;
        }
    }

    if (something == "wipe") {
        Utils::wipeDataFiles();
        eInfo("Wiped and exit...");
        std::exit(0);
    }

    if (something == "empty")
        something = "";

    return something;
}
