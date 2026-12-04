#include "GameScreen_Internal.h"

namespace ng
{

    Player GameScreen::currentActor() const
    {
        return game_.phase() == Phase::RelocateBase ? game_.mustRelocatePlayer() : game_.current();
    }

    bool GameScreen::isComputerTurn() const
    {
        return vsComputer() && !game_.isOver() && currentActor() == Player::Two;
    }

    void GameScreen::afterStateChange(Result r)
    {
        checkEliminations();
        setMessage(describe(r));
        // Seul un coup accepté modifie le plateau : c'est le seul cas où le cache lourd doit être recalculé
        if (r == Result::Ok)
            highlightCacheDirty_ = true;
        hasCachedHover_ = false;
    }

    void GameScreen::invalidateHighlightCache()
    {
        highlightCacheDirty_ = true;
        hasCachedHover_ = false;
    }

    void GameScreen::ensureHighlightCache()
    {
        const size_t N = static_cast<size_t>(game_.board().width()) * game_.board().height();
        if (highlightCacheDirty_ || highlightLegal_.size() != N)
        {
            rebuildHighlightCache(); // met highlightCacheDirty_ à false en interne ou ici
            highlightCacheDirty_ = false;
        }
    }

    void GameScreen::startAiThinking()
    {
        if (aiBusy_.load())
            return;
        if (aiThread_.joinable())
            aiThread_.join();
        aiBusy_ = true;
        aiReady_ = false;

        Game snapshot = game_;
        aiThread_ = std::thread([this, snapshot]() {
                                    Move m = mcts_.chooseMove(snapshot, kAiThinkMs);
                                    aiMove_ = m;          // écrit avant la publication de aiReady_
                                    aiReady_.store(true); // rend aiMove_ visible au thread principal
                                });
    }

    void GameScreen::applyAiMove()
    {
        if (aiThread_.joinable())
            aiThread_.join();
        aiBusy_ = false;
        aiReady_ = false;

        Result r = Result::WrongPhase;
        switch (aiMove_.kind)
        {
        case Move::Kind::Square:
            r = game_.placeSquare(aiMove_.pos);
            break;
        case Move::Kind::EndTurn:
            r = game_.endTurn();
            break;
        case Move::Kind::Base:
            r = game_.placeBase(aiMove_.pos);
            break;
        case Move::Kind::Relocate:
            r = game_.relocateBase(aiMove_.pos);
            break;
        }

        if (r == Result::Ok)
            afterStateChange(r);
        else
            fallbackAiMove();
    }

    void GameScreen::fallbackAiMove()
    {
        Result r = Result::WrongPhase;

        switch (game_.phase())
        {
        case Phase::PlaceBaseP1:
        case Phase::PlaceBaseP2:
        case Phase::PlaceBaseP3:
        case Phase::PlaceBaseP4:
        {
            auto cells = game_.legalInitialBasePlacements();
            if (!cells.empty())
            {
                std::uniform_int_distribution<size_t> d(0, cells.size() - 1);
                r = game_.placeBase(cells[d(rng_)]);
            }
            break;
        }
        case Phase::RelocateBase:
        {
            auto cells = game_.legalBaseRelocations();
            if (!cells.empty())
            {
                std::uniform_int_distribution<size_t> d(0, cells.size() - 1);
                r = game_.relocateBase(cells[d(rng_)]);
            }
            break;
        }
        case Phase::PlaySquares:
        {
            auto cells = game_.legalSquarePlacements();
            // Aucune pose possible : on termine le tour
            if (cells.empty())
            {
                r = game_.endTurn();
                break;
            }
            std::uniform_int_distribution<size_t> d(0, cells.size() - 1);
            r = game_.placeSquare(cells[d(rng_)]);
            break;
        }
        default:
            break;
        }

        // Garde-fou : tour en cours, rien joue, au moins une pose faite -> fin de tour
        if (r != Result::Ok && game_.phase() == Phase::PlaySquares && game_.placedThisTurn() >= 1)
            r = game_.endTurn();

        afterStateChange(r);
    }

    void GameScreen::playComputerTurn()
    {
        if (aiLevel_ == AiLevel::Easy)
        {
            // IA facile : coups legaux aleatoires, avec un delai pour qu'on les voie
            const Uint64 now = SDL_GetTicks();
            if (now - lastEasyMoveTicks_ < kEasyDelayMs)
                return;
            lastEasyMoveTicks_ = now;
            fallbackAiMove();
            return;
        }

        // IA experte : MCTS
        if (aiReady_.load())
            applyAiMove();
        else if (!aiBusy_.load())
            startAiThinking();
    }

    bool GameScreen::cachedBaseTopLeftForCell(Pos cell, Pos *topLeft) const
    {
        const int W = game_.board().width(), H = game_.board().height();
        bool found = false;
        int bestDist = 1 << 30;
        for (int dy = -1; dy <= 0; ++dy)
            for (int dx = -1; dx <= 0; ++dx)
            {
                const int x = cell.x + dx, y = cell.y + dy;
                if (x < 0 || y < 0 || x + 1 >= W || y + 1 >= H)
                    continue;
                if (!highlightLegal_[static_cast<size_t>(y) * W + x])
                    continue;
                // Distance (doublee pour rester entiere) entre le curseur et le centre de la base.
                const int dc = std::abs(2 * cell.x + 1 - (2 * x + 1)) + std::abs(2 * cell.y + 1 - (2 * y + 1));
                if (dc < bestDist)
                {
                    bestDist = dc;
                    *topLeft = Pos{x, y};
                    found = true;
                }
            }
        return found;
    }

    void GameScreen::rebuildHighlightCache()
    {

        const Board &b = game_.board();
        const int W = b.width(), H = b.height();
        const size_t N = static_cast<size_t>(W) * H;
        highlightLegal_.assign(N, 0);
        highlightForbidden_.assign(N, 0);

        const Phase ph = game_.phase();
        const Player actor = currentActor();

        if (ph == Phase::PlaceBaseP1 || ph == Phase::PlaceBaseP2 || ph == Phase::PlaceBaseP3 || ph == Phase::PlaceBaseP4 || ph == Phase::RelocateBase)
        {
            const int minGap = (ph == Phase::RelocateBase) ? rules::kMinRelocateGap : rules::kMinBaseGap;

            // Filtre local : pas de flood-fill, seulement occupation et distance.
            // En multijoueur, toute base adverse existante doit respecter l'ecart.
            for (int y = 0; y + 1 < H; ++y)
            {
                for (int x = 0; x + 1 < W; ++x)
                {
                    const Pos tl{x, y};
                    const size_t i = static_cast<size_t>(y) * W + x;
                    bool tooClose = false;
                    for (int pi = 0; pi < game_.playerCount(); ++pi)
                    {
                        const Player other = static_cast<Player>(pi);
                        Pos enemyBase;
                        if (other != actor && rules::findBase(b, other, &enemyBase) && !rules::baseDistanceOk(tl, enemyBase, minGap))
                        {
                            tooClose = true;
                            break;
                        }
                    }
                    if (tooClose)
                    {
                        highlightForbidden_[i] = 1;
                        continue;
                    }
                    if (!rules::baseAreaIsEmpty(b, tl))
                        continue;
                    highlightLegal_[i] = 1; // candidat visuel, valide exactement au clic
                }
            }
        }
        else if (ph == Phase::PlaySquares)
        {
            for (int y = 0; y < H; ++y)
            {
                for (int x = 0; x < W; ++x)
                    if (rules::canPlaceSquare(b, actor, Pos{x, y}, nullptr))
                        highlightLegal_[static_cast<size_t>(y) * W + x] = 1;
            }
        }

        hasCachedHover_ = false;
    }

    void GameScreen::checkEliminations()
    {
        const int seats = std::clamp(game_.playerCount(), 2, kMaxPlayers);
        for (int i = 0; i < seats; ++i)
        {
            const Player pl = static_cast<Player>(i);
            const bool alive = game_.hp(pl) > 0;
            if (prevAlive_[i] == 1 && !alive)
            {
                eliminatedPlayer_ = pl;
                eliminationUntil_ = SDL_GetTicks() + 3000;
            }
            prevAlive_[i] = alive ? 1 : 0;
        }
    }

    void GameScreen::syncHp()
    {
        invalidateHighlightCache();
        maxHp_ = kMaxHitPoints;
        for (int i = 0; i < kMaxPlayers; ++i)
        {
            const Player pl = static_cast<Player>(i);
            prevHp_[i] = game_.hp(pl);
            lostFlash_[i] = 0.f;
        }

        for (int i = 0; i < kMaxPlayers; ++i)
            prevAlive_[i] = game_.hp(static_cast<Player>(i)) > 0 ? 1 : 0;
    }

} // namespace ng