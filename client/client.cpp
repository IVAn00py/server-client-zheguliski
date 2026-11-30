#pragma comment(lib, "ws2_32.lib")

#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <string>
#include <windows.h>
#include <thread>
#include <fmt/core.h>
#define PORT 8080

void receive(const SOCKET connectSocket) {
    char messageBuffer[1024];
    int bytesReceived;
    while (true) {
        bytesReceived = recv(connectSocket, messageBuffer, sizeof(messageBuffer), 0);
        if (bytesReceived > 0) {
            messageBuffer[bytesReceived] = '\0';
            fmt::print("\n{}\n", messageBuffer);
        }
        else {
            fmt::print("Server close the connection\n");
            exit(0);
        }
    }
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    WSADATA wsaData;
    auto result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) {
        fmt::print("WSAStartup failed with error: {}\n", result);
        return 1;
    }

    SOCKET client = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (client == INVALID_SOCKET) {
        fmt::print("socket() failed with error: {}\n", WSAGetLastError());
        return 1;
    }

    sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(PORT);
    inet_pton(AF_INET, "127.0.0.1", &serverAddr.sin_addr);

    result = connect(client, (sockaddr*)&serverAddr, sizeof(serverAddr));

    if (result != 0) {
        fmt::print("connect() failed with error: {}\n", WSAGetLastError());
        closesocket(client);
        return 1;
    }

    fmt::print("Connected\n");
    std::string username;
    std::string password;
    std::string message;


    std::cout << "Name: ";
    std::getline(std::cin, username);
    std::cout << "Password: ";
    std::getline(std::cin, password);
    std::string userInfo = username + ":" + password;

    int sendResult = send(client, userInfo.c_str(), userInfo.length(), 0);
    if (sendResult == SOCKET_ERROR) {
        fmt::print("send() failed with error: {}\n", WSAGetLastError());
    }

    char authBuf[10];
    int recvRes = recv(client, authBuf, sizeof(authBuf), 0);
    if (recvRes > 0) {
        authBuf[recvRes] = '\0';
        std::string ans(authBuf);
        if (ans == "ERR") {
            fmt::print("Неверный пароль! В доступе отказано.\n");
            closesocket(client);
            return 1;
        }
    }

    std::thread receiveThread(receive, client);
    receiveThread.detach();
    fmt::print("Enter message\n");
    while (true) {
        std::getline(std::cin, message);

        sendResult = send(client, message.c_str(), message.size(), 0);
        if (sendResult == SOCKET_ERROR) {
            fmt::print("send() failed with error: {}\n", WSAGetLastError());
        }
    }
}