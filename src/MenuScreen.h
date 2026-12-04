#pragma once
#include <SDL3/SDL.h>
#include <string>

namespace ng
{

    enum class GameMode
    {
        None,
        VsComputerEasy,
        VsComputerHard,
        LocalOneVsOne,
        Host,
        Join,
        LoadSave
    };

    class MenuScreen
    {
    public:
        MenuScreen() = default;
        ~MenuScreen();

        bool init();
        GameMode run();
        bool wantsLoad() const { return loadRequested_; }
        int gridWidth() const { return gridW_; }
        int gridHeight() const { return gridH_; }
        const std::string &playerName() const { return playerName_; }
        void setNotice(const std::string &notice) { notice_ = notice; }

    private:
        static constexpr int kButtonCount = 5;

        // Page Size : mise en page
        static constexpr float kLabelY = 190.f; // libelle au-dessus du champ
        static constexpr float kFieldY = 220.f; // champ de saisie
        static constexpr float kFieldW = 130.f;
        static constexpr float kFieldH = 56.f;
        static constexpr float kStepW = 44.f; // boutons - et +
        static constexpr float kStepH = 56.f;
        static constexpr float kStepGap = 10.f; // espace bouton / champ
        static constexpr float kColGap = 50.f;  // espace entre les deux colonnes
        static constexpr float kErrorY = 310.f;

        struct Button
        {
            float x = 0, y = 0, w = 0, h = 0;
            std::string label;
            std::string sub;
            GameMode mode = GameMode::None;
            int goPage = -1; // page a ouvrir, -1 = bouton final
            bool isBack = false;
            bool isLoad = false;
        };

        enum class Page
        {
            Main,
            Offline,
            Computer,
            Online,
            NewOrLoad,
            Size,
            Name
        };
        enum class Field
        {
            Width,
            Height
        };

        Page page_ = Page::Main;
        int buttonCount_ = 0;

        void showPage(Page p);
        void activate(int i);
        int buttonAt(float mx, float my) const;
        float colX(Field f) const;          // coin gauche de la colonne du champ
        void stepField(Field f, int delta); // +1 / -1
        bool hitField(Field f, float mx, float my) const;
        bool hitStep(Field f, int delta, float mx, float my) const;
        void handleEvent(const SDL_Event &e);
        void render();
        void drawRoundedRect(float x, float y, float w, float h, float radius);
        void drawText(float x, float y, const std::string &s, float scale);
        void drawField(float x, float y, float w, const char *label, const std::string &value, bool focused);
        void drawStep(float x, float y, const char *symbol);
        bool commitSize(); // valide les brouillons et les copie dans gridW_/gridH_

        SDL_Window *window_ = nullptr;
        SDL_Renderer *renderer_ = nullptr;

        Button buttons_[kButtonCount];
        int selected_ = 0;
        int hover_ = -1;
        bool running_ = true;
        GameMode choice_ = GameMode::None;

        GameMode pendingMode_ = GameMode::None; // LocalOneVsOne ou Host
        bool loadRequested_ = false;
        std::string notice_;

        // Taille de la grille
        int gridW_ = 20;
        int gridH_ = 20;
        Field focus_ = Field::Width;
        std::string draftW_ = "20";
        std::string draftH_ = "20";
        bool sizeError_ = false;
        std::string playerName_ = "Player";
        bool nameError_ = false;
        bool fresh_ = false; // true : la prochaine frappe remplace la valeur

        Uint64 lastTicks_ = 0;
        float time_ = 0.f;
    };

} // namespace ng