#pragma comment(lib, "ws2_32.lib")
#include <winsock2.h> 
#include <iostream>
#include <string>
#include <thread>
#include <mutex>
#include <list>
#include <vector> 
#include <fmt/core.h> 
#include "DataBase.h"

#define PORT 8080

std::list<SOCKET> clients;
std::mutex Mutex;


struct UserData {
    std::string salt;
    std::string hash;
};
std::vector<UserData> usersDb;
std::vector<std::string> usernames;
std::mutex DbMutex;


std::string GetSalt() {
    std::string salt = "";
    for (int i = 0; i < 4; i++) {
        salt += std::to_string(rand() % 10);
    }
    return salt;
}

std::string HashPass(const std::string& pass, const std::string& salt) {
    std::string input = pass + salt;
    unsigned long hash = 5381;
    for (char c : input) {
        hash = ((hash << 5) + hash) + c;
    }
    return std::to_string(hash);
}

void HandleClient(const SOCKET clientSocket) {
    char messageBuffer[1024];
    std::string userInfo;
    int bytesReceived = recv(clientSocket, messageBuffer, sizeof(messageBuffer), 0);
    if (bytesReceived > 0) {
        messageBuffer[bytesReceived] = '\0';
        userInfo = messageBuffer;
    }
    int pos = userInfo.find(":");
    std::string username = userInfo.substr(0, pos);
    std::string password = userInfo.substr(pos + 1);


    {
        std::lock_guard<std::mutex> dbLock(DbMutex);
        bool userFound = false;
        int userIndex = -1;

        for (size_t i = 0; i < usernames.size(); i++) {
            if (usernames[i] == username) {
                userFound = true;
                userIndex = i;
                break;
            }
        }

        if (!userFound) {
            std::string salt = GetSalt();
            std::string hash = HashPass(password, salt);
            usernames.push_back(username);
            usersDb.push_back({ salt, hash });
            fmt::print("New user registered: {}\n", username);
            send(clientSocket, "REG", 3, 0);
        }
        else {
            std::string salt = usersDb[userIndex].salt;
            std::string expectedHash = usersDb[userIndex].hash;
            std::string actualHash = HashPass(password, salt);

            if (expectedHash != actualHash) {
                fmt::print("Wrong password for user: {}\n", username);
                send(clientSocket, "ERR", 3, 0);
                closesocket(clientSocket);
                return;
            }
            else {
                fmt::print("User: {} connected\n", username);
                send(clientSocket, "OK", 2, 0);
            }
        }
    }

    while (bytesReceived > 0) {
        bytesReceived = recv(clientSocket, messageBuffer, sizeof(messageBuffer), 0);
        if (bytesReceived <= 0) break;
        messageBuffer[bytesReceived] = '\0';
        std::lock_guard<std::mutex> lock(Mutex);
        std::string message = "[" + username + "]: " + messageBuffer;
        fmt::print("{}\n", message);
        for (const auto client : clients) {
            if (client != clientSocket)
                send(client, message.c_str(), message.size(), 0);
        }
    }

    clients.remove(clientSocket);
    fmt::print("{}: Disconnected\n", username);
}

int main() {
    SetConsoleCP(CP_UTF8);
    SetConsoleOutputCP(CP_UTF8);
    srand(time(NULL));

    print();

    WSADATA wsaData;
    auto result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) {
        fmt::print("WSAStartup failed with error: {}\n", result);
        return 1;
    }

    SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listener == INVALID_SOCKET) {
        fmt::print("socket() failed with error: {}\n", WSAGetLastError());
        closesocket(listener);
        return 1;
    }

    sockaddr_in serverInfo;
    serverInfo.sin_family = AF_INET;
    serverInfo.sin_port = htons(PORT);
    serverInfo.sin_addr.s_addr = INADDR_ANY;

    result = bind(listener, (sockaddr*)&serverInfo, sizeof(serverInfo));
    if (result != 0) {
        fmt::print("bind() failed with error: {}\n", result);
        closesocket(listener);
        return 1;
    }
    result = listen(listener, SOMAXCONN);
    if (result != 0) {
        fmt::print("listen() failed with error: {}\n", result);
        closesocket(listener);
        return 1;
    }

    result = openDB();
    if (result != 0) {
        fmt::print(stderr, "create database failed: {}\n", result);
    }

    result = createTable();
    if (result != 0) {
        fmt::print(stderr, "create table failed: {}\n", result);
    }

    while (true) {
        SOCKET clientSocket = accept(listener, NULL, NULL);
        if (clientSocket == INVALID_SOCKET) {
            fmt::print("accept() failed with error: {}\n", WSAGetLastError());
            closesocket(listener);
            WSACleanup();
            return 1;
        }
        clients.push_back(clientSocket);

        std::thread clientThread(HandleClient, clientSocket);
        clientThread.detach();
    }
}