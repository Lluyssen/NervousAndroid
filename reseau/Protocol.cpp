#include "Protocol.h"
#include <sstream>
namespace ng::net
{
    namespace
    {
        const char *kindName(ActionKind k)
        {
            switch (k)
            {
            case ActionKind::Base:
                return "BASE";
            case ActionKind::Square:
                return "SQUARE";
            case ActionKind::End:
                return "END";
            case ActionKind::Relocate:
                return "RELOCATE";
            }
            return "END";
        }

        std::optional<ActionKind> parseKind(const std::string &s)
        {
            if (s == "BASE")
                return ActionKind::Base;
            if (s == "SQUARE")
                return ActionKind::Square;
            if (s == "END")
                return ActionKind::End;
            if (s == "RELOCATE")
                return ActionKind::Relocate;
            return std::nullopt;
        }

        bool needsPos(ActionKind k) 
        { 
            return k != ActionKind::End; 
        }

        std::optional<Action> readAction(std::istringstream &in, ActionKind k)
        {
            Action a;
            a.kind = k;
            if (needsPos(k) && !(in >> a.pos.x >> a.pos.y))
                return std::nullopt;
            std::string x;
            if (in >> x)
                return std::nullopt;
            return a;
        }
    }

    std::string encode(CommandKind command)
    { 
        return command == CommandKind::Save ? "SAVE" : ""; 
    }

    std::optional<CommandKind> decodeCommand(const std::string &line)
    {
        if (line == "SAVE")
            return CommandKind::Save;
        return std::nullopt;
    }

    std::string encode(const Action &a)
    {
        std::ostringstream o;
        o << kindName(a.kind);
        if (needsPos(a.kind))
            o << ' ' << a.pos.x << ' ' << a.pos.y;
        return o.str();
    }
    
    std::optional<Action> decodeAction(const std::string &line)
    {
        std::istringstream in(line);
        std::string w;
        if (!(in >> w))
            return {};
        auto k = parseKind(w);
        return k ? readAction(in, *k) : std::nullopt;
    }

    std::string encode(const ServerMsg &m)
    {
        std::ostringstream o;
        switch (m.type)
        {
        case MsgType::Welcome:
            o << "WELCOME " << static_cast<int>(m.you) + 1 << ' ' << m.width << ' ' << m.height << ' ' << (m.resumed ? 1 : 0) << ' ' << (m.host ? 1 : 0);
            break;
        case MsgType::Start:
            o << "START " << m.players;
            break;
        case MsgType::ActionMsg:
            o << "ACTION " << static_cast<int>(m.actor) + 1 << ' ' << encode(m.action);
            break;
        case MsgType::Reject:
            o << "REJECT " << (m.code.empty() ? std::to_string(static_cast<int>(m.reason)) : m.code);
            break;
        case MsgType::PlayerLeft:
            o << "PLAYER_LEFT " << m.leftSeat;
            break;
        case MsgType::Lobby:
            o << "LOBBY " << m.lobby.size();
            for (const auto &e : m.lobby)
                o << ' ' << e.seat << ' ' << (e.host ? 1 : 0) << ' ' << e.name.size() << ':' << e.name;
            break;
        case MsgType::Snapshot:
            o << "SNAPSHOT " << m.width << ' ' << m.height << ' ' << m.players << ' ' << static_cast<int>(m.phase) << ' ' << static_cast<int>(m.current) << ' ' << static_cast<int>(m.relocating) << ' ' << m.placed << ' ' << m.winner;
            for (int i = 0; i < 4; ++i)
                o << ' ' << m.hp[i];
            for (int v : m.cells)
                o << ' ' << v;
            break;
        case MsgType::PlayerReturned:
            o << "PLAYER_RETURNED " << m.leftSeat;
            break;
        case MsgType::Saved:
            o << "SAVED";
            break;
        case MsgType::HostLeft:
            o << "HOST_LEFT";
            break;
        case MsgType::Disconnected:
            break;
        }
        return o.str();
    }

    std::optional<ServerMsg> decodeServerMsg(const std::string &line)
    {
        std::istringstream in(line);
        std::string w;
        if (!(in >> w))
            return {};
        ServerMsg m;
        if (w == "SAVED")
        {
            m.type = MsgType::Saved;
            return m;
        }
        if (w == "HOST_LEFT")
        {
            m.type = MsgType::HostLeft;
            return m;
        }
        if (w == "WELCOME")
        {
            int n, r = 0, hst = 0;
            if (!(in >> n >> m.width >> m.height))
                return {};
            in >> r >> hst; // champs optionnels pour compatibilite
            if (n < 1 || n > 4)
                return {};
            m.type = MsgType::Welcome;
            m.you = static_cast<Player>(n - 1);
            m.resumed = r != 0;
            m.host = hst != 0;
            return m;
        }
        if (w == "SNAPSHOT")
        {
            int ph, cur, rel;
            if (!(in >> m.width >> m.height >> m.players >> ph >> cur >> rel >> m.placed >> m.winner) || m.width < kMinGridDimension || m.height < kMinGridDimension || m.width > kMaxGridDimension || m.height > kMaxGridDimension || m.players < 2 || m.players > 4 || ph < 0 || ph > static_cast<int>(Phase::GameOver) || cur < 0 || cur >= m.players || rel < 0 || rel >= m.players)
                return {};
            m.type = MsgType::Snapshot;
            m.phase = static_cast<Phase>(ph);
            m.current = static_cast<Player>(cur);
            m.relocating = static_cast<Player>(rel);
            for (int &i : m.hp)
                if (!(in >> i))
                    return {};
            m.cells.resize(static_cast<size_t>(m.width * m.height));
            for (int &v : m.cells)
                if (!(in >> v) || v < 0 || v > static_cast<int>(Cell::Base4))
                    return {};
            std::string extra;
            if (in >> extra)
                return {};
            return m;
        }
        if (w == "START")
        {
            m.type = MsgType::Start;
            if (!(in >> m.players))
                m.players = 2;
            if (m.players < 2 || m.players > 4)
                return {};
            return m;
        }
        if (w == "ACTION")
        {
            int n;
            std::string kw;
            if (!(in >> n >> kw) || n < 1 || n > 4)
                return {};
            auto k = parseKind(kw);
            if (!k)
                return {};
            auto a = readAction(in, *k);
            if (!a)
                return {};
            m.type = MsgType::ActionMsg;
            m.actor = static_cast<Player>(n - 1);
            m.action = *a;
            return m;
        }
        if (w == "REJECT")
        {
            if (!(in >> m.code))
                return {};
            m.type = MsgType::Reject;
            try
            {
                m.reason = static_cast<Result>(std::stoi(m.code));
            }
            catch (...)
            {
            }
            return m;
        }
        if (w == "PLAYER_RETURNED")
        {
            m.type = MsgType::PlayerReturned;
            if (!(in >> m.leftSeat) || m.leftSeat < 1 || m.leftSeat > 4)
                return {};
            return m;
        }
        if (w == "PLAYER_LEFT")
        {
            m.type = MsgType::PlayerLeft;
            if (!(in >> m.leftSeat) || m.leftSeat < 1 || m.leftSeat > 4)
                return {};
            return m;
        }
        if (w == "LOBBY")
        {
            size_t n;
            if (!(in >> n) || n > 4)
                return {};
            m.type = MsgType::Lobby;
            for (size_t i = 0; i < n; i++)
            {
                LobbyEntry e;
                int host;
                size_t len;
                if (!(in >> e.seat >> host >> len) || e.seat < 1 || e.seat > 4 || len > 16)
                    return {};
                in.get();
                e.name.resize(len);
                in.read(&e.name[0], static_cast<std::streamsize>(len));
                if (!in)
                    return {};
                e.host = host != 0;
                m.lobby.push_back(e);
            }
            return m;
        }
        return {};
    }

    Result apply(Game &g, const Action &a)
    {
        switch (a.kind)
        {
        case ActionKind::Base:
            return g.placeBase(a.pos);
        case ActionKind::Square:
            return g.placeSquare(a.pos);
        case ActionKind::End:
            return g.endTurn();
        case ActionKind::Relocate:
            return g.relocateBase(a.pos);
        }
        return Result::WrongPhase;
    }
}
