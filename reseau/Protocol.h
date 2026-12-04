#pragma once
#include <optional>
#include <string>
#include <vector>
#include "Game.h"
namespace ng::net
{
    enum class ActionKind
    {
        Base,
        Square,
        End,
        Relocate
    };

    enum class CommandKind
    {
        Save
    };

    struct Action
    {
        ActionKind kind = ActionKind::End;
        Pos pos{0, 0};
    };

    enum class MsgType
    {
        Welcome,
        Start,
        ActionMsg,
        Reject,
        PlayerLeft,
        Disconnected,
        Lobby,
        Snapshot,
        PlayerReturned,
        Saved,
        HostLeft
    };

    struct LobbyEntry
    {
        int seat = 0;
        std::string name;
        bool host = false;
    };

    struct ServerMsg
    {
        MsgType type = MsgType::Start;
        Player you = Player::One;
        int width = 0, height = 0, players = 2;
        Player actor = Player::One;
        Action action;
        Result reason = Result::Ok;
        bool resumed = false;
        bool host = false; // WELCOME : ce siege est-il l'hote ?
        std::string code;
        int leftSeat = 0;
        std::vector<LobbyEntry> lobby;
        Phase phase = Phase::PlaceBaseP1;
        Player current = Player::One, relocating = Player::One;
        int placed = 0, winner = -1;
        int hp[4] = {4, 4, 4, 4};
        std::vector<int> cells;
    };
    
    std::string encode(const Action &);
    std::optional<Action> decodeAction(const std::string &);
    std::string encode(CommandKind);
    std::optional<CommandKind> decodeCommand(const std::string &);
    std::string encode(const ServerMsg &);
    std::optional<ServerMsg> decodeServerMsg(const std::string &);
    Result apply(Game &, const Action &);
}
