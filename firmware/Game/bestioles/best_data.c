/* Bestioles : données du jeu (types, attaques, bestioles, objets, dresseurs).
 *
 * L'organisation des attaques (catégorie physique / spéciale / statut, cible
 * soi ou adversaire, effet avec une chance en %) et des paliers de stats
 * reprend celle du moteur de combat PokeCClone (Leonardo Tórtoro Pereira,
 * licence MIT, voir LICENSE-PokeCClone.md). Toutes les données ici sont
 * originales. */

#include "best.h"

/* ---- Types --------------------------------------------------------------- */

const char *const type_name[T_COUNT] = {
    "NORMAL", "FEU", "EAU", "PLANTE", "FOUDRE", "ROCHE",
    "VENT", "GLACE", "INSECTE", "METAL", "OMBRE", "ESPRIT"
};

const uint16_t type_color[T_COUNT] = {
    RGB565(168, 160, 130), RGB565(240, 110, 50), RGB565(80, 140, 240), RGB565(100, 190, 80),
    RGB565(245, 200, 40), RGB565(180, 150, 80), RGB565(150, 170, 245), RGB565(130, 215, 215),
    RGB565(160, 185, 40), RGB565(170, 170, 200), RGB565(100, 80, 140), RGB565(240, 90, 150),
};

/* Ligne = type de l'attaque, colonne = type du défenseur, dans l'ordre
 * NOR FEU EAU PLA FOU ROC VEN GLA INS MET OMB ESP.
 * '+' = super efficace, '-' = peu efficace, '0' = sans effet */
static const char chart[T_COUNT][T_COUNT + 1] = {
    ".....-...-.-",   /* NORMAL  */
    ".--+.-.+++..",   /* FEU     */
    ".+--.+......",   /* EAU     */
    ".-+-.+-.--..",   /* PLANTE  */
    "..+--0+..+..",   /* FOUDRE  */
    ".+.-+.+++-..",   /* ROCHE   */
    "...+--..+-..",   /* VENT    */
    ".--+..+-.-..",   /* GLACE   */
    ".-.+..-..-++",   /* INSECTE */
    ".--.-+.+.-..",   /* METAL   */
    ".........--+",   /* OMBRE   */
    "+........-0-",   /* ESPRIT  */
};

static int eff1(int atk, int def)
{
    if (def >= T_COUNT)
        return 2;
    switch (chart[atk][def])
    {
        case '+': return 4;
        case '-': return 1;
        case '0': return 0;
        default:  return 2;
    }
}

int type_eff(int atk, int def1, int def2)
{
    int e = eff1(atk, def1);
    if (def2 != def1)
        e *= eff1(atk, def2);
    else
        e *= 2;
    return e;   /* 4 = normal */
}

const char *const status_name[] = { "", "BRU", "PAR", "PSN", "PSN", "SOM", "GEL", "KO" };

/* ---- Attaques ------------------------------------------------------------ */

enum {
    M_NONE, M_LUTTE,
    /* Normal */
    M_COUP_EPAULE, M_GRIFFURE, M_ROULE_BOULE, M_RUEE, M_GRAND_FRACAS, M_ASSAUT,
    M_VIF_ELAN, M_DOUBLE_BAFFE, M_COUP_SEC, M_CRI_AIGU, M_GRIMACE, M_GONFLEMENT,
    M_SIESTE, M_DANSE_LAME, M_CHANT_DOUX,
    /* Feu */
    M_TISON, M_CRACHEFLAMME, M_FOUET_ARDENT, M_POING_BRAISE, M_FLAMBEE, M_FOURNAISE, M_CHALEUR,
    /* Eau */
    M_BULLES, M_GICLEUR, M_QUEUE_ECUME, M_RESSAC, M_DEFERLANTE, M_GRAND_GEYSER, M_SOURCE,
    /* Plante */
    M_RONCE, M_SUCE_SEVE, M_FEUILLES_VIVES, M_RACINES, M_FLEAU_VERT, M_RAYON_CHLORO, M_POLLEN,
    /* Foudre */
    M_DECHARGE, M_ARC_VOLT, M_POING_STATIQUE, M_COURT_CIRCUIT, M_ORAGE, M_FULGURANCE, M_CHAMP_STATIQUE,
    /* Roche */
    M_GRAVILLON, M_COUP_DE_ROC, M_AVALANCHE, M_EBOULIS, M_TREMBLEMENT, M_MENHIR, M_CARAPACE, M_SABLE,
    /* Vent */
    M_SOUFFLE, M_BEC_PIQUE, M_PLONGEON, M_LAME_AIR, M_RAFALE, M_CYCLONE, M_VENT_ARRIERE,
    /* Glace */
    M_GIVRE, M_PIC_GLACE, M_VENT_POLAIRE, M_CROC_GIVRE, M_RAYON_GEL, M_TEMPETE_BLANCHE, M_MIROIR_GLACE,
    /* Insecte */
    M_DARD, M_AIGUILLON, M_ESSAIM, M_VROMBISSEMENT, M_MANDIBULES, M_CORNE_FURIE, M_FIL_COLLANT,
    /* Métal */
    M_LAME_ACIER, M_RIVET, M_MARTEAU, M_CANON_CHROME, M_ENCLUME, M_METEORITE, M_BLINDAGE,
    /* Ombre */
    M_CROC_NOIR, M_GRIFFE_SOMBRE, M_ORBE_OBSCUR, M_LARCIN, M_ECLIPSE, M_NEANT, M_MAUVAIS_OEIL, M_BRUME_TOXIQUE,
    /* Esprit */
    M_ONDE_MENTALE, M_TELEPATHIE, M_PRISME, M_RAYON_LUNE, M_PSYCHOFLUX, M_REVELATION, M_MEDITATION, M_SOIN,
    /* Propres à une famille */
    M_ECLAT_AURORE, M_SOUFFLE_BOREAL, M_FAILLE, M_NUIT_ETERNELLE, M_CROC_DRAGON, M_SPORE_FOLLE,
    M_COQUILLE_VIVE, M_FOUDRE_BEC,
    M_COUNT
};

#define PH CAT_PHYS
#define SP CAT_SPEC
#define SA CAT_STATUS
#define EN TGT_ENEMY
#define SE TGT_SELF

const move_def_t moves[M_COUNT] = {
    [M_NONE]  = { "---",          T_NORMAL, PH, 0, 0, 0, EN, EF_NONE, 0, 0, 0 },
    [M_LUTTE] = { "Lutte",        T_NORMAL, PH, 50, 100, 1, EN, EF_RECOIL, 100, 0, 25 },

    [M_COUP_EPAULE]  = { "Coup d'Epaule", T_NORMAL, PH, 40, 100, 35, EN, EF_NONE, 0, 0, 0 },
    [M_GRIFFURE]     = { "Griffure",      T_NORMAL, PH, 50, 95, 30, EN, EF_CRIT, 0, 0, 0 },
    [M_ROULE_BOULE]  = { "Roule-Boule",   T_NORMAL, PH, 65, 95, 20, EN, EF_NONE, 0, 0, 0 },
    [M_RUEE]         = { "Ruee",          T_NORMAL, PH, 80, 100, 15, EN, EF_NONE, 0, 0, 0 },
    [M_GRAND_FRACAS] = { "Grand Fracas",  T_NORMAL, PH, 100, 90, 10, EN, EF_FLINCH, 20, 0, 0 },
    [M_ASSAUT]       = { "Assaut Total",  T_NORMAL, PH, 120, 100, 10, EN, EF_RECOIL, 100, 0, 33 },
    [M_VIF_ELAN]     = { "Vif Elan",      T_NORMAL, PH, 40, 100, 30, EN, EF_PRIO, 0, 0, 0 },
    [M_DOUBLE_BAFFE] = { "Double Baffe",  T_NORMAL, PH, 18, 90, 15, EN, EF_MULTI, 0, 0, 0 },
    [M_COUP_SEC]     = { "Coup Sec",      T_NORMAL, PH, 1, 100, 20, EN, EF_FIXED, 0, 0, 0 },
    [M_CRI_AIGU]     = { "Cri Aigu",      T_NORMAL, SA, 0, 100, 40, EN, EF_STAT, 100, STAT_ATQ, -1 },
    [M_GRIMACE]      = { "Grimace",       T_NORMAL, SA, 0, 100, 30, EN, EF_STAT, 100, STAT_DEF, -1 },
    [M_GONFLEMENT]   = { "Gonflement",    T_NORMAL, SA, 0, 0, 30, SE, EF_STAT, 100, STAT_DEF, 1 },
    [M_SIESTE]       = { "Sieste",        T_NORMAL, SA, 0, 0, 10, SE, EF_REST, 100, 0, 0 },
    [M_DANSE_LAME]   = { "Danse Lame",    T_NORMAL, SA, 0, 0, 20, SE, EF_STAT, 100, STAT_ATQ, 2 },
    [M_CHANT_DOUX]   = { "Chant Doux",    T_NORMAL, SA, 0, 55, 15, EN, EF_STATUS, 100, 0, ST_SOMMEIL },

    [M_TISON]        = { "Tison",         T_FEU, SP, 40, 100, 25, EN, EF_STATUS, 10, 0, ST_BRULE },
    [M_CRACHEFLAMME] = { "Crache-Flamme", T_FEU, SP, 55, 100, 20, EN, EF_STATUS, 10, 0, ST_BRULE },
    [M_FOUET_ARDENT] = { "Fouet Ardent",  T_FEU, PH, 70, 100, 20, EN, EF_STATUS, 10, 0, ST_BRULE },
    [M_POING_BRAISE] = { "Poing Braise",  T_FEU, PH, 80, 100, 15, EN, EF_STATUS, 10, 0, ST_BRULE },
    [M_FLAMBEE]      = { "Flambee",       T_FEU, SP, 90, 100, 15, EN, EF_STATUS, 10, 0, ST_BRULE },
    [M_FOURNAISE]    = { "Fournaise",     T_FEU, SP, 110, 85, 5, EN, EF_STATUS, 30, 0, ST_BRULE },
    [M_CHALEUR]      = { "Chaleur",       T_FEU, SA, 0, 0, 20, SE, EF_STAT, 100, STAT_ATS, 2 },

    [M_BULLES]       = { "Bulles",        T_EAU, SP, 40, 100, 30, EN, EF_STAT, 10, STAT_VIT, -1 },
    [M_GICLEUR]      = { "Gicleur",       T_EAU, SP, 55, 100, 25, EN, EF_NONE, 0, 0, 0 },
    [M_QUEUE_ECUME]  = { "Queue d'Ecume", T_EAU, PH, 70, 100, 20, EN, EF_NONE, 0, 0, 0 },
    [M_RESSAC]       = { "Ressac",        T_EAU, PH, 80, 100, 15, EN, EF_FLINCH, 20, 0, 0 },
    [M_DEFERLANTE]   = { "Deferlante",    T_EAU, SP, 90, 100, 15, EN, EF_NONE, 0, 0, 0 },
    [M_GRAND_GEYSER] = { "Grand Geyser",  T_EAU, SP, 110, 80, 5, EN, EF_NONE, 0, 0, 0 },
    [M_SOURCE]       = { "Source",        T_EAU, SA, 0, 0, 10, SE, EF_HEAL, 100, 0, 50 },

    [M_RONCE]          = { "Ronce",          T_PLANTE, PH, 45, 100, 25, EN, EF_NONE, 0, 0, 0 },
    [M_SUCE_SEVE]      = { "Suce-Seve",      T_PLANTE, SP, 45, 100, 25, EN, EF_DRAIN, 100, 0, 50 },
    [M_FEUILLES_VIVES] = { "Feuilles Vives", T_PLANTE, SP, 65, 95, 20, EN, EF_CRIT, 0, 0, 0 },
    [M_RACINES]        = { "Racines",        T_PLANTE, SP, 75, 100, 10, EN, EF_DRAIN, 100, 0, 50 },
    [M_FLEAU_VERT]     = { "Fleau Vert",     T_PLANTE, PH, 90, 100, 15, EN, EF_NONE, 0, 0, 0 },
    [M_RAYON_CHLORO]   = { "Rayon Chloro",   T_PLANTE, SP, 110, 90, 5, EN, EF_NONE, 0, 0, 0 },
    [M_POLLEN]         = { "Pollen",         T_PLANTE, SA, 0, 75, 15, EN, EF_STATUS, 100, 0, ST_SOMMEIL },

    [M_DECHARGE]       = { "Decharge",       T_FOUDRE, SP, 40, 100, 30, EN, EF_STATUS, 10, 0, ST_PARA },
    [M_ARC_VOLT]       = { "Arc Volt",       T_FOUDRE, SP, 60, 100, 20, EN, EF_STATUS, 10, 0, ST_PARA },
    [M_POING_STATIQUE] = { "Poing Statique", T_FOUDRE, PH, 75, 100, 15, EN, EF_STATUS, 10, 0, ST_PARA },
    [M_COURT_CIRCUIT]  = { "Court-Circuit",  T_FOUDRE, PH, 85, 100, 15, EN, EF_RECOIL, 100, 0, 15 },
    [M_ORAGE]          = { "Orage",          T_FOUDRE, SP, 90, 100, 15, EN, EF_STATUS, 10, 0, ST_PARA },
    [M_FULGURANCE]     = { "Fulgurance",     T_FOUDRE, SP, 110, 70, 5, EN, EF_STATUS, 30, 0, ST_PARA },
    [M_CHAMP_STATIQUE] = { "Champ Statique", T_FOUDRE, SA, 0, 90, 20, EN, EF_STATUS, 100, 0, ST_PARA },

    [M_GRAVILLON]   = { "Gravillon",    T_ROCHE, PH, 50, 90, 25, EN, EF_NONE, 0, 0, 0 },
    [M_COUP_DE_ROC] = { "Coup de Roc",  T_ROCHE, PH, 60, 100, 20, EN, EF_NONE, 0, 0, 0 },
    [M_AVALANCHE]   = { "Avalanche",    T_ROCHE, PH, 75, 90, 10, EN, EF_FLINCH, 30, 0, 0 },
    [M_EBOULIS]     = { "Eboulis",      T_ROCHE, SP, 80, 100, 15, EN, EF_NONE, 0, 0, 0 },
    [M_TREMBLEMENT] = { "Tremblement",  T_ROCHE, PH, 95, 100, 10, EN, EF_NONE, 0, 0, 0 },
    [M_MENHIR]      = { "Menhir",       T_ROCHE, PH, 115, 80, 5, EN, EF_NONE, 0, 0, 0 },
    [M_CARAPACE]    = { "Carapace",     T_ROCHE, SA, 0, 0, 20, SE, EF_STAT, 100, STAT_DEF, 2 },
    [M_SABLE]       = { "Jet de Sable", T_ROCHE, SA, 0, 100, 15, EN, EF_STAT, 100, STAT_PRE, -1 },

    [M_SOUFFLE]       = { "Souffle",       T_VENT, SP, 40, 100, 35, EN, EF_NONE, 0, 0, 0 },
    [M_BEC_PIQUE]     = { "Bec Pique",     T_VENT, PH, 50, 100, 30, EN, EF_CRIT, 0, 0, 0 },
    [M_PLONGEON]      = { "Plongeon",      T_VENT, PH, 70, 100, 20, EN, EF_NONE, 0, 0, 0 },
    [M_LAME_AIR]      = { "Lame d'Air",    T_VENT, SP, 75, 95, 15, EN, EF_FLINCH, 20, 0, 0 },
    [M_RAFALE]        = { "Rafale",        T_VENT, SP, 90, 100, 10, EN, EF_NONE, 0, 0, 0 },
    [M_CYCLONE]       = { "Cyclone",       T_VENT, SP, 110, 75, 5, EN, EF_CONFUSE, 30, 0, 0 },
    [M_VENT_ARRIERE]  = { "Vent Arriere",  T_VENT, SA, 0, 0, 20, SE, EF_STAT, 100, STAT_VIT, 2 },

    [M_GIVRE]           = { "Givre",           T_GLACE, SP, 40, 100, 25, EN, EF_STATUS, 10, 0, ST_GEL },
    [M_PIC_GLACE]       = { "Pic de Glace",    T_GLACE, PH, 45, 100, 25, EN, EF_PRIO, 0, 0, 0 },
    [M_VENT_POLAIRE]    = { "Vent Polaire",    T_GLACE, SP, 60, 95, 15, EN, EF_STAT, 100, STAT_VIT, -1 },
    [M_CROC_GIVRE]      = { "Croc Givre",      T_GLACE, PH, 70, 95, 15, EN, EF_STATUS, 10, 0, ST_GEL },
    [M_RAYON_GEL]       = { "Rayon Gel",       T_GLACE, SP, 90, 100, 10, EN, EF_STATUS, 10, 0, ST_GEL },
    [M_TEMPETE_BLANCHE] = { "Tempete Blanche", T_GLACE, SP, 110, 70, 5, EN, EF_STATUS, 10, 0, ST_GEL },
    [M_MIROIR_GLACE]    = { "Miroir de Glace", T_GLACE, SA, 0, 0, 20, SE, EF_STAT, 100, STAT_DFS, 2 },

    [M_DARD]          = { "Dard",          T_INSECTE, PH, 40, 100, 35, EN, EF_NONE, 0, 0, 0 },
    [M_AIGUILLON]     = { "Aiguillon",     T_INSECTE, PH, 45, 100, 25, EN, EF_STATUS, 30, 0, ST_POISON },
    [M_ESSAIM]        = { "Essaim",        T_INSECTE, PH, 25, 90, 20, EN, EF_MULTI, 0, 0, 0 },
    [M_VROMBISSEMENT] = { "Vrombissement", T_INSECTE, SP, 70, 100, 15, EN, EF_STAT, 10, STAT_DFS, -1 },
    [M_MANDIBULES]    = { "Mandibules",    T_INSECTE, PH, 80, 100, 15, EN, EF_NONE, 0, 0, 0 },
    [M_CORNE_FURIE]   = { "Corne Furie",   T_INSECTE, PH, 115, 85, 10, EN, EF_NONE, 0, 0, 0 },
    [M_FIL_COLLANT]   = { "Fil Collant",   T_INSECTE, SA, 0, 95, 40, EN, EF_STAT, 100, STAT_VIT, -2 },

    [M_LAME_ACIER]   = { "Lame d'Acier",  T_METAL, PH, 50, 100, 30, EN, EF_CRIT, 0, 0, 0 },
    [M_RIVET]        = { "Rivet",         T_METAL, PH, 65, 100, 20, EN, EF_NONE, 0, 0, 0 },
    [M_MARTEAU]      = { "Marteau",       T_METAL, PH, 85, 90, 15, EN, EF_FLINCH, 20, 0, 0 },
    [M_CANON_CHROME] = { "Canon Chrome",  T_METAL, SP, 85, 100, 10, EN, EF_STAT, 10, STAT_DFS, -1 },
    [M_ENCLUME]      = { "Enclume",       T_METAL, PH, 95, 95, 10, EN, EF_NONE, 0, 0, 0 },
    [M_METEORITE]    = { "Meteorite",     T_METAL, PH, 110, 85, 5, EN, EF_STAT_SELF, 20, STAT_ATQ, 1 },
    [M_BLINDAGE]     = { "Blindage",      T_METAL, SA, 0, 0, 15, SE, EF_STAT, 100, STAT_DEF, 2 },

    [M_CROC_NOIR]      = { "Croc Noir",      T_OMBRE, PH, 55, 100, 25, EN, EF_FLINCH, 10, 0, 0 },
    [M_GRIFFE_SOMBRE]  = { "Griffe Sombre",  T_OMBRE, PH, 70, 100, 15, EN, EF_CRIT, 0, 0, 0 },
    [M_ORBE_OBSCUR]    = { "Orbe Obscur",    T_OMBRE, SP, 80, 100, 15, EN, EF_STAT, 20, STAT_DFS, -1 },
    [M_LARCIN]         = { "Larcin",         T_OMBRE, PH, 85, 100, 15, EN, EF_DRAIN, 100, 0, 25 },
    [M_ECLIPSE]        = { "Eclipse",        T_OMBRE, SP, 95, 100, 10, EN, EF_NONE, 0, 0, 0 },
    [M_NEANT]          = { "Neant",          T_OMBRE, SP, 115, 85, 5, EN, EF_NONE, 0, 0, 0 },
    [M_MAUVAIS_OEIL]   = { "Mauvais Oeil",   T_OMBRE, SA, 0, 60, 15, EN, EF_STATUS, 100, 0, ST_SOMMEIL },
    [M_BRUME_TOXIQUE]  = { "Brume Toxique",  T_OMBRE, SA, 0, 85, 10, EN, EF_STATUS, 100, 0, ST_TOXIK },

    [M_ONDE_MENTALE] = { "Onde Mentale", T_ESPRIT, SP, 50, 100, 25, EN, EF_CONFUSE, 10, 0, 0 },
    [M_TELEPATHIE]   = { "Telepathie",   T_ESPRIT, SP, 65, 100, 20, EN, EF_NONE, 0, 0, 0 },
    [M_PRISME]       = { "Prisme",       T_ESPRIT, SP, 75, 100, 15, EN, EF_STATUS, 10, 0, ST_PARA },
    [M_RAYON_LUNE]   = { "Rayon Lune",   T_ESPRIT, PH, 80, 100, 15, EN, EF_CRIT, 0, 0, 0 },
    [M_PSYCHOFLUX]   = { "Psychoflux",   T_ESPRIT, SP, 90, 100, 10, EN, EF_STAT, 10, STAT_DFS, -1 },
    [M_REVELATION]   = { "Revelation",   T_ESPRIT, SP, 115, 85, 5, EN, EF_NONE, 0, 0, 0 },
    [M_MEDITATION]   = { "Meditation",   T_ESPRIT, SA, 0, 0, 20, SE, EF_STAT, 100, STAT_ATS, 2 },
    [M_SOIN]         = { "Soin",         T_ESPRIT, SA, 0, 0, 10, SE, EF_HEAL, 100, 0, 50 },

    [M_ECLAT_AURORE]    = { "Eclat d'Aurore",  T_ESPRIT, SP, 120, 90, 5, EN, EF_ALLUP, 10, 0, 0 },
    [M_SOUFFLE_BOREAL]  = { "Souffle Boreal",  T_GLACE, SP, 120, 90, 5, EN, EF_STATUS, 20, 0, ST_GEL },
    [M_FAILLE]          = { "Faille",          T_ROCHE, PH, 120, 90, 5, EN, EF_FLINCH, 20, 0, 0 },
    [M_NUIT_ETERNELLE]  = { "Nuit Eternelle",  T_OMBRE, SP, 120, 90, 5, EN, EF_STATUS, 30, 0, ST_SOMMEIL },
    [M_CROC_DRAGON]     = { "Croc Dragon",     T_VENT, PH, 100, 95, 10, EN, EF_CRIT, 0, 0, 0 },
    [M_SPORE_FOLLE]     = { "Spore Folle",     T_PLANTE, SA, 0, 100, 10, EN, EF_STATUS, 100, 0, ST_SOMMEIL },
    [M_COQUILLE_VIVE]   = { "Coquille Vive",   T_INSECTE, SA, 0, 0, 15, SE, EF_STAT, 100, STAT_DFS, 2 },
    [M_FOUDRE_BEC]      = { "Bec Foudre",      T_FOUDRE, PH, 85, 100, 15, EN, EF_STATUS, 30, 0, ST_PARA },
};

const int nb_moves = M_COUNT;

int move_maxpp(int mv)
{
    return moves[mv].pp;
}

/* Attaques par type, de la plus faible à la plus forte (apprises au fil des
 * niveaux), puis l'attaque de statut du type */
static const uint8_t type_tiers[T_COUNT][7] = {
    [T_NORMAL]  = { M_COUP_EPAULE, M_GRIFFURE, M_ROULE_BOULE, M_RUEE, M_GRAND_FRACAS, M_ASSAUT, M_DANSE_LAME },
    [T_FEU]     = { M_TISON, M_CRACHEFLAMME, M_FOUET_ARDENT, M_POING_BRAISE, M_FLAMBEE, M_FOURNAISE, M_CHALEUR },
    [T_EAU]     = { M_BULLES, M_GICLEUR, M_QUEUE_ECUME, M_RESSAC, M_DEFERLANTE, M_GRAND_GEYSER, M_SOURCE },
    [T_PLANTE]  = { M_RONCE, M_SUCE_SEVE, M_FEUILLES_VIVES, M_RACINES, M_FLEAU_VERT, M_RAYON_CHLORO, M_POLLEN },
    [T_FOUDRE]  = { M_DECHARGE, M_ARC_VOLT, M_POING_STATIQUE, M_COURT_CIRCUIT, M_ORAGE, M_FULGURANCE, M_CHAMP_STATIQUE },
    [T_ROCHE]   = { M_GRAVILLON, M_COUP_DE_ROC, M_AVALANCHE, M_EBOULIS, M_TREMBLEMENT, M_MENHIR, M_CARAPACE },
    [T_VENT]    = { M_SOUFFLE, M_BEC_PIQUE, M_PLONGEON, M_LAME_AIR, M_RAFALE, M_CYCLONE, M_VENT_ARRIERE },
    [T_GLACE]   = { M_GIVRE, M_PIC_GLACE, M_VENT_POLAIRE, M_CROC_GIVRE, M_RAYON_GEL, M_TEMPETE_BLANCHE, M_MIROIR_GLACE },
    [T_INSECTE] = { M_DARD, M_AIGUILLON, M_ESSAIM, M_VROMBISSEMENT, M_MANDIBULES, M_CORNE_FURIE, M_FIL_COLLANT },
    [T_METAL]   = { M_LAME_ACIER, M_RIVET, M_MARTEAU, M_CANON_CHROME, M_ENCLUME, M_METEORITE, M_BLINDAGE },
    [T_OMBRE]   = { M_CROC_NOIR, M_GRIFFE_SOMBRE, M_ORBE_OBSCUR, M_LARCIN, M_ECLIPSE, M_NEANT, M_MAUVAIS_OEIL },
    [T_ESPRIT]  = { M_ONDE_MENTALE, M_TELEPATHIE, M_PRISME, M_RAYON_LUNE, M_PSYCHOFLUX, M_REVELATION, M_MEDITATION },
};

/* Niveaux d'apprentissage : attaques du 1er type, du 2e type */
static const uint8_t lv_t1[6] = { 1, 9, 17, 26, 37, 49 };
static const uint8_t lv_t2[4] = { 12, 22, 32, 44 };

/* Liste (niveau, attaque) d'une espèce, triée par niveau */
static int full_learnset(int sp, uint8_t lv[], uint8_t mv[])
{
    const species_t *s = &species[sp];
    int n = 0, j = (s->seed % 5) - 2;   /* décalage propre à l'espèce */

#define ADD(L, M) do { int l_ = (L); if (l_ < 1) l_ = 1; lv[n] = (uint8_t)l_; mv[n] = (M); n++; } while (0)
    ADD(1, M_COUP_EPAULE);
    ADD(1, (s->seed & 1) ? M_CRI_AIGU : M_GRIMACE);
    if (s->type1 == T_NORMAL)
    {
        ADD(7 + j, M_VIF_ELAN);
        for (int t = 1; t < 6; t++)
            ADD(lv_t1[t] + j, type_tiers[T_NORMAL][t]);
    }
    else
    {
        ADD(4, type_tiers[s->type1][0]);
        for (int t = 1; t < 6; t++)
            ADD(lv_t1[t] + j, type_tiers[s->type1][t]);
        ADD(20 + j, M_ROULE_BOULE);
    }
    ADD(14 + j, type_tiers[s->type1][6]);
    if (s->type2 != s->type1 && s->type2 < T_COUNT)
    {
        for (int t = 0; t < 4; t++)
            ADD(lv_t2[t] + j, type_tiers[s->type2][t]);
        ADD(35 + j, type_tiers[s->type2][6]);
    }
    if (s->seed % 3 == 0)
        ADD(30 + j, M_SIESTE);
    if (s->sig_move)
        ADD(s->sig_level, s->sig_move);
#undef ADD

    /* tri par insertion (liste courte) */
    for (int a = 1; a < n; a++)
        for (int b = a; b > 0 && lv[b - 1] > lv[b]; b--)
        {
            uint8_t t = lv[b]; lv[b] = lv[b - 1]; lv[b - 1] = t;
            t = mv[b]; mv[b] = mv[b - 1]; mv[b - 1] = t;
        }
    return n;
}

int learnset(int sp, int lv_from, int lv_to, uint8_t *out, int max)
{
    uint8_t lv[24], mv[24];
    int n = full_learnset(sp, lv, mv), k = 0;
    for (int i = 0; i < n && k < max; i++)
        if (lv[i] >= lv_from && lv[i] <= lv_to)
        {
            bool dup = false;
            for (int d = 0; d < k; d++)
                dup |= out[d] == mv[i];
            if (!dup)
                out[k++] = mv[i];
        }
    return k;
}

/* ---- Bestioles ----------------------------------------------------------- */

#define S1(n, t1, t2, hp, at, df, as, ds, vi, cr, xp, el, et, pl, sd, st, c1, c2, sm, sl, d) \
    { n, t1, t2, hp, at, df, as, ds, vi, cr, xp, el, et, pl, sd, st, c1, c2, sm, sl, d }
#define NO T_NONE

const species_t species[SP_COUNT] = {
    [SP_NONE] = { "?", T_NORMAL, NO, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 0, "" },

    [SP_BRINDILLE] = S1("Brindille", T_PLANTE, NO, 45, 49, 49, 60, 60, 45, 45, 64, 16, SP_RAMURE, P_QUAD, 11, 1, C_GREEN, C_BROWN, 0, 0,
        "Une pousse sur le dos qui grandit au soleil."),
    [SP_RAMURE] = S1("Ramure", T_PLANTE, NO, 60, 62, 64, 78, 78, 58, 45, 142, 34, SP_SYLVESTRE, P_QUAD, 11, 2, C_GREEN, C_BROWN, 0, 0,
        "Ses branches abritent de petits oiseaux."),
    [SP_SYLVESTRE] = S1("Sylvestre", T_PLANTE, T_ROCHE, 80, 92, 110, 95, 90, 68, 45, 236, 0, 0, P_QUAD, 11, 3, C_GREEN, C_BROWN, M_SPORE_FOLLE, 40,
        "On dit qu'une foret entiere pousse sur lui."),

    [SP_BRAISOU] = S1("Braisou", T_FEU, NO, 39, 52, 43, 60, 50, 65, 45, 62, 16, SP_FLAMBEAU, P_DRAGON, 23, 1, C_ORANGE, C_YELLOW, 0, 0,
        "Sa queue fume quand il est content."),
    [SP_FLAMBEAU] = S1("Flambeau", T_FEU, NO, 58, 64, 58, 80, 65, 80, 45, 142, 36, SP_PYRODRAC, P_DRAGON, 23, 2, C_ORANGE, C_YELLOW, 0, 0,
        "Il eclaire les grottes pour ses amis."),
    [SP_PYRODRAC] = S1("Pyrodrac", T_FEU, T_VENT, 78, 94, 78, 109, 85, 100, 45, 240, 0, 0, P_DRAGON, 23, 3, C_ORANGE, C_YELLOW, M_CROC_DRAGON, 42,
        "Ses ailes de braise portent tres haut."),

    [SP_GOUTTIN] = S1("Gouttin", T_EAU, NO, 44, 48, 65, 50, 64, 43, 45, 63, 16, SP_TORRENTIN, P_FISH, 37, 1, C_BLUE, C_CREAM, 0, 0,
        "Il crache de l'eau fraiche en riant."),
    [SP_TORRENTIN] = S1("Torrentin", T_EAU, NO, 59, 63, 80, 65, 80, 58, 45, 142, 36, SP_ABYSSAURE, P_FISH, 37, 2, C_BLUE, C_CREAM, 0, 0,
        "Il nage contre les rapides sans effort."),
    [SP_ABYSSAURE] = S1("Abyssaure", T_EAU, T_OMBRE, 79, 83, 100, 85, 105, 78, 45, 239, 0, 0, P_FISH, 37, 3, C_NAVY, C_CYAN, M_LARCIN, 40,
        "Il vit au plus profond des lacs sombres."),

    [SP_PIAF] = S1("Piaf", T_NORMAL, T_VENT, 40, 45, 40, 35, 35, 56, 255, 50, 18, SP_RAPACE, P_BIRD, 3, 1, C_BROWN, C_CREAM, 0, 0,
        "Il chante des le lever du soleil."),
    [SP_RAPACE] = S1("Rapace", T_NORMAL, T_VENT, 63, 60, 55, 50, 50, 71, 120, 122, 34, SP_AQUILON, P_BIRD, 3, 2, C_BROWN, C_CREAM, 0, 0,
        "Il surveille son territoire de haut."),
    [SP_AQUILON] = S1("Aquilon", T_NORMAL, T_VENT, 83, 85, 75, 70, 70, 101, 45, 216, 0, 0, P_BIRD, 3, 3, C_BROWN, C_GOLD, M_FOUDRE_BEC, 40,
        "Ses battements d'ailes levent des tempetes."),

    [SP_MULOT] = S1("Mulot", T_NORMAL, NO, 30, 56, 35, 25, 35, 72, 255, 51, 20, SP_RATOR, P_QUAD, 5, 1, C_TAN, C_CREAM, 0, 0,
        "Il ronge tout, meme les cailloux."),
    [SP_RATOR] = S1("Rator", T_NORMAL, NO, 55, 81, 60, 50, 70, 97, 127, 145, 0, 0, P_QUAD, 5, 2, C_BROWN, C_CREAM, M_DOUBLE_BAFFE, 25,
        "Ses dents ne cessent jamais de pousser."),

    [SP_CHENILLOU] = S1("Chenillou", T_INSECTE, NO, 45, 30, 35, 20, 20, 45, 255, 39, 7, SP_COCOUF, P_SERPENT, 41, 1, C_LIME, C_YELLOW, 0, 0,
        "Il mange trois fois son poids en feuilles."),
    [SP_COCOUF] = S1("Cocouf", T_INSECTE, NO, 50, 20, 55, 25, 25, 30, 120, 72, 10, SP_PAPILUME, P_BLOB, 41, 2, C_LIME, C_CREAM, M_COQUILLE_VIVE, 7,
        "Il dort dans son cocon en revant de ciel."),
    [SP_PAPILUME] = S1("Papilume", T_INSECTE, T_ESPRIT, 60, 45, 50, 90, 80, 70, 45, 178, 0, 0, P_BAT, 41, 3, C_PURPLE, C_YELLOW, 0, 0,
        "Ses ailes poudrees brillent la nuit."),

    [SP_BOURDIN] = S1("Bourdin", T_INSECTE, T_VENT, 40, 50, 40, 30, 30, 60, 255, 52, 22, SP_FRELONIX, P_BUG, 19, 1, C_YELLOW, C_BLACK, 0, 0,
        "Il butine en bourdonnant tres fort."),
    [SP_FRELONIX] = S1("Frelonix", T_INSECTE, T_METAL, 65, 90, 70, 45, 60, 90, 90, 159, 0, 0, P_BUG, 19, 3, C_YELLOW, C_BLACK, 0, 0,
        "Son dard d'acier perce les planches."),

    [SP_GLUON] = S1("Gluon", T_EAU, NO, 60, 40, 50, 55, 50, 30, 190, 60, 26, SP_GLUTANTE, P_BLOB, 7, 1, C_CYAN, C_WHITE, 0, 0,
        "Une goutte gelatineuse un peu collante."),
    [SP_GLUTANTE] = S1("Glutante", T_EAU, T_OMBRE, 90, 60, 75, 80, 75, 40, 75, 158, 0, 0, P_BLOB, 7, 3, C_TEAL, C_PURPLE, M_BRUME_TOXIQUE, 30,
        "Elle avale tout ce qui flotte."),

    [SP_CAILLOU] = S1("Caillou", T_ROCHE, NO, 40, 80, 100, 30, 30, 20, 255, 60, 25, SP_ROCABIL, P_GOLEM, 13, 1, C_GRAY, C_TAN, 0, 0,
        "On le prend souvent pour une pierre."),
    [SP_ROCABIL] = S1("Rocabil", T_ROCHE, NO, 55, 95, 115, 45, 45, 35, 120, 137, 40, SP_MONTAGOR, P_GOLEM, 13, 2, C_GRAY, C_TAN, 0, 0,
        "Il descend les pentes en roulant."),
    [SP_MONTAGOR] = S1("Montagor", T_ROCHE, T_METAL, 80, 120, 130, 55, 65, 45, 45, 223, 0, 0, P_GOLEM, 13, 3, C_SLATE, C_GOLD, M_FAILLE, 50,
        "Un pas de lui fait trembler la vallee."),

    [SP_ETINCEL] = S1("Etincel", T_FOUDRE, NO, 35, 55, 40, 50, 50, 90, 190, 82, 26, SP_VOLTARO, P_QUAD, 29, 1, C_YELLOW, C_ORANGE, 0, 0,
        "Ses joues crepitent quand il a peur."),
    [SP_VOLTARO] = S1("Voltaro", T_FOUDRE, NO, 60, 90, 55, 90, 80, 110, 75, 172, 0, 0, P_QUAD, 29, 3, C_YELLOW, C_NAVY, M_FOUDRE_BEC, 35,
        "Il court plus vite que l'eclair."),

    [SP_FLOCONNE] = S1("Floconne", T_GLACE, NO, 50, 40, 45, 65, 70, 50, 190, 75, 30, SP_GIVRELLE, P_GHOST, 31, 1, C_ICE, C_WHITE, 0, 0,
        "Elle danse dans les tempetes de neige."),
    [SP_GIVRELLE] = S1("Givrelle", T_GLACE, T_ESPRIT, 70, 50, 65, 100, 105, 80, 75, 170, 0, 0, P_GHOST, 31, 3, C_ICE, C_PINK, M_SOUFFLE_BOREAL, 45,
        "Son souffle fige les lacs en un instant."),

    [SP_SPECTREL] = S1("Spectrel", T_OMBRE, NO, 30, 35, 30, 100, 35, 80, 190, 62, 25, SP_OMBRAGE, P_GHOST, 47, 1, C_PURPLE, C_BLACK, 0, 0,
        "Un petit nuage d'ombre farceur."),
    [SP_OMBRAGE] = S1("Ombrage", T_OMBRE, T_ESPRIT, 45, 50, 45, 115, 55, 95, 90, 142, 38, SP_CAUCHEMAR, P_GHOST, 47, 2, C_PURPLE, C_BLACK, 0, 0,
        "Il se cache dans l'ombre des gens."),
    [SP_CAUCHEMAR] = S1("Cauchemar", T_OMBRE, T_ESPRIT, 60, 65, 60, 130, 75, 110, 45, 225, 0, 0, P_GHOST, 47, 3, C_PLUM, C_RED, M_NUIT_ETERNELLE, 50,
        "Il se nourrit des mauvais reves."),

    [SP_CHAMPI] = S1("Champi", T_PLANTE, T_OMBRE, 35, 70, 55, 45, 55, 25, 190, 57, 24, SP_CHAMPIGNARD, P_PLANT, 53, 1, C_RED, C_CREAM, M_SPORE_FOLLE, 15,
        "Il pousse la nuit au pied des arbres."),
    [SP_CHAMPIGNARD] = S1("Champignard", T_PLANTE, T_OMBRE, 60, 95, 80, 60, 80, 30, 75, 142, 0, 0, P_PLANT, 53, 3, C_RED, C_CREAM, 0, 0,
        "Ses spores endorment toute la foret."),

    [SP_PINCETTE] = S1("Pincette", T_EAU, T_ROCHE, 30, 65, 100, 35, 25, 35, 225, 65, 28, SP_CARAPINCE, P_CRAB, 59, 1, C_RED, C_CREAM, 0, 0,
        "Elle pince les orteils sur la plage."),
    [SP_CARAPINCE] = S1("Carapince", T_EAU, T_ROCHE, 55, 95, 130, 50, 45, 60, 60, 166, 0, 0, P_CRAB, 59, 3, C_RUST, C_CREAM, 0, 0,
        "Sa pince peut briser un rocher."),

    [SP_FOUISSE] = S1("Fouisse", T_ROCHE, NO, 40, 55, 45, 25, 40, 60, 255, 53, 26, SP_FOUISSOR, P_QUAD, 61, 1, C_BROWN, C_PINK, 0, 0,
        "Il creuse des tunnels sous les champs."),
    [SP_FOUISSOR] = S1("Fouissor", T_ROCHE, T_METAL, 65, 85, 75, 45, 60, 85, 90, 149, 0, 0, P_QUAD, 61, 3, C_BROWN, C_SLATE, 0, 0,
        "Ses griffes d'acier fendent la roche."),

    [SP_LUCINE] = S1("Lucine", T_ESPRIT, NO, 25, 20, 15, 105, 55, 90, 200, 62, 18, SP_PSYLIS, P_BIPED, 67, 1, C_PINK, C_GOLD, 0, 0,
        "Elle devine ce que l'on va dire."),
    [SP_PSYLIS] = S1("Psylis", T_ESPRIT, NO, 40, 35, 30, 120, 70, 105, 100, 140, 38, SP_ORACLYS, P_BIPED, 67, 2, C_PINK, C_GOLD, 0, 0,
        "Elle fait flotter les objets autour d'elle."),
    [SP_ORACLYS] = S1("Oraclys", T_ESPRIT, T_VENT, 55, 50, 45, 135, 95, 120, 50, 225, 0, 0, P_BIPED, 67, 3, C_PINK, C_GOLD, 0, 0,
        "On dit qu'elle voit l'avenir."),

    [SP_FERRAILLE] = S1("Ferraille", T_METAL, NO, 50, 60, 80, 40, 50, 30, 190, 60, 22, SP_ROBOTIX, P_GOLEM, 71, 1, C_SLATE, C_CYAN, 0, 0,
        "Un petit tas de boulons qui marche."),
    [SP_ROBOTIX] = S1("Robotix", T_METAL, NO, 65, 80, 100, 60, 70, 50, 90, 142, 40, SP_TITANOX, P_GOLEM, 71, 2, C_SLATE, C_CYAN, 0, 0,
        "Il repare les machines qu'il touche."),
    [SP_TITANOX] = S1("Titanox", T_METAL, T_FOUDRE, 80, 110, 120, 90, 80, 70, 45, 230, 0, 0, P_GOLEM, 71, 3, C_SLATE, C_YELLOW, 0, 0,
        "Son coeur est une dynamo electrique."),

    [SP_VIPEREAU] = S1("Vipereau", T_OMBRE, T_PLANTE, 35, 60, 44, 40, 54, 55, 190, 58, 22, SP_VIPEREINE, P_SERPENT, 73, 1, C_GREEN, C_PURPLE, 0, 0,
        "Il se cache dans les hautes herbes."),
    [SP_VIPEREINE] = S1("Vipereine", T_OMBRE, T_PLANTE, 60, 95, 69, 65, 79, 80, 75, 153, 0, 0, P_SERPENT, 73, 3, C_GREEN, C_PURPLE, M_BRUME_TOXIQUE, 28,
        "Son regard paralyse ses proies."),

    [SP_NOCTULE] = S1("Noctule", T_OMBRE, T_VENT, 40, 45, 35, 30, 40, 55, 255, 49, 22, SP_VAMPIRELLE, P_BAT, 79, 1, C_PURPLE, C_TEAL, 0, 0,
        "Elle dort la tete en bas dans les grottes."),
    [SP_VAMPIRELLE] = S1("Vampirelle", T_OMBRE, T_VENT, 75, 80, 70, 65, 75, 90, 90, 159, 0, 0, P_BAT, 79, 3, C_PLUM, C_TEAL, 0, 0,
        "Elle vole sans aucun bruit."),

    [SP_YETINOU] = S1("Yetinou", T_GLACE, NO, 60, 65, 55, 40, 45, 40, 190, 70, 32, SP_BLIZZARO, P_BIPED, 83, 1, C_WHITE, C_SKY, 0, 0,
        "Il adore les batailles de boules de neige."),
    [SP_BLIZZARO] = S1("Blizzaro", T_GLACE, T_ROCHE, 90, 105, 85, 60, 70, 60, 60, 180, 0, 0, P_BIPED, 83, 3, C_WHITE, C_SKY, 0, 0,
        "Il dort sous la neige tout l'ete."),

    [SP_MAGMOU] = S1("Magmou", T_FEU, T_ROCHE, 50, 60, 70, 50, 50, 30, 190, 72, 33, SP_VOLCANOR, P_GOLEM, 89, 1, C_RUST, C_ORANGE, 0, 0,
        "Sa peau de lave sent le soufre."),
    [SP_VOLCANOR] = S1("Volcanor", T_FEU, T_ROCHE, 80, 100, 100, 80, 70, 45, 60, 185, 0, 0, P_GOLEM, 89, 3, C_RUST, C_ORANGE, 0, 0,
        "Un petit volcan qui gronde quand il s'enerve."),

    [SP_MEDULINE] = S1("Meduline", T_EAU, T_ESPRIT, 40, 40, 35, 50, 100, 70, 190, 67, 30, SP_MEDUSIA, P_GHOST, 97, 1, C_CYAN, C_PINK, 0, 0,
        "Elle flotte au gre des courants."),
    [SP_MEDUSIA] = S1("Medusia", T_EAU, T_ESPRIT, 80, 70, 65, 80, 120, 100, 60, 180, 0, 0, P_GHOST, 97, 3, C_CYAN, C_PINK, 0, 0,
        "Ses filaments brillent dans l'eau noire."),

    [SP_FLEURETTE] = S1("Fleurette", T_PLANTE, NO, 45, 35, 50, 60, 70, 40, 190, 64, 21, SP_FLORABELLE, P_PLANT, 101, 1, C_PINK, C_GREEN, 0, 0,
        "Son parfum attire tous les insectes."),
    [SP_FLORABELLE] = S1("Florabelle", T_PLANTE, T_ESPRIT, 75, 55, 70, 100, 100, 60, 75, 168, 0, 0, P_PLANT, 101, 3, C_PINK, C_GREEN, 0, 0,
        "Sa danse fait eclore les bourgeons."),

    [SP_CUMULO] = S1("Cumulo", T_VENT, NO, 45, 30, 50, 55, 60, 50, 190, 61, 28, SP_NIMBUS, P_BLOB, 103, 1, C_WHITE, C_SKY, 0, 0,
        "Un nuage dodu qui suit les promeneurs."),
    [SP_NIMBUS] = S1("Nimbus", T_VENT, T_FOUDRE, 75, 50, 75, 105, 90, 85, 75, 170, 0, 0, P_BLOB, 103, 3, C_SLATE, C_YELLOW, 0, 0,
        "Quand il se fache, il tonne."),

    [SP_ANGUILEC] = S1("Anguilec", T_EAU, T_FOUDRE, 45, 50, 40, 60, 40, 70, 190, 66, 30, SP_ANGUITOR, P_SERPENT, 107, 1, C_NAVY, C_YELLOW, 0, 0,
        "Elle grille les poissons d'une decharge."),
    [SP_ANGUITOR] = S1("Anguitor", T_EAU, T_FOUDRE, 75, 80, 65, 95, 65, 95, 75, 170, 0, 0, P_SERPENT, 107, 3, C_NAVY, C_YELLOW, 0, 0,
        "Il illumine le fond de la mer."),

    [SP_SABLON] = S1("Sablon", T_ROCHE, NO, 50, 75, 85, 20, 30, 40, 255, 60, 25, SP_DUNOR, P_BLOB, 109, 1, C_TAN, C_BROWN, 0, 0,
        "Une boule de sable qui roule au vent."),
    [SP_DUNOR] = S1("Dunor", T_ROCHE, T_VENT, 75, 100, 110, 45, 55, 65, 90, 158, 0, 0, P_BLOB, 109, 3, C_TAN, C_BROWN, 0, 0,
        "Il souleve des tempetes de sable."),

    [SP_CACTOU] = S1("Cactou", T_PLANTE, NO, 50, 75, 60, 50, 50, 35, 190, 64, 30, SP_CACTOR, P_PLANT, 113, 1, C_LIME, C_PINK, 0, 0,
        "Il garde l'eau dans son corps piquant."),
    [SP_CACTOR] = S1("Cactor", T_PLANTE, T_ROCHE, 80, 105, 85, 75, 70, 50, 60, 172, 0, 0, P_PLANT, 113, 3, C_GREEN, C_PINK, 0, 0,
        "Ses epines volent comme des fleches."),

    [SP_PINGOUILLE] = S1("Pingouille", T_GLACE, T_EAU, 50, 50, 50, 50, 50, 50, 190, 66, 30, SP_EMPINGO, P_BIRD, 127, 1, C_NAVY, C_WHITE, 0, 0,
        "Il glisse sur le ventre en criant."),
    [SP_EMPINGO] = S1("Empingo", T_GLACE, T_EAU, 80, 80, 75, 75, 80, 70, 60, 175, 0, 0, P_BIRD, 127, 3, C_NAVY, C_GOLD, 0, 0,
        "Il guide sa colonie a travers la banquise."),

    [SP_COFFROU] = S1("Coffrou", T_METAL, T_OMBRE, 55, 85, 105, 55, 85, 50, 75, 160, 0, 0, P_GOLEM, 131, 2, C_GOLD, C_BROWN, M_LARCIN, 20,
        "Il se fait passer pour un coffre au tresor."),

    [SP_FEUFOLLET] = S1("Feufollet", T_FEU, T_OMBRE, 40, 30, 40, 70, 55, 70, 190, 61, 28, SP_BRASILLON, P_GHOST, 137, 1, C_ORANGE, C_PURPLE, 0, 0,
        "Une petite flamme qui egare les voyageurs."),
    [SP_BRASILLON] = S1("Brasillon", T_FEU, T_OMBRE, 60, 45, 60, 110, 80, 90, 75, 170, 0, 0, P_GHOST, 137, 3, C_ORANGE, C_PLUM, 0, 0,
        "Son feu froid ne brule que les ames."),

    [SP_COLIMOU] = S1("Colimou", T_INSECTE, T_ROCHE, 45, 45, 90, 40, 70, 20, 190, 62, 30, SP_SPIRALOR, P_CRAB, 139, 1, C_MINT, C_TAN, M_COQUILLE_VIVE, 10,
        "Il rentre dans sa coquille au moindre bruit."),
    [SP_SPIRALOR] = S1("Spiralor", T_INSECTE, T_ROCHE, 70, 70, 125, 60, 95, 30, 60, 170, 0, 0, P_CRAB, 139, 3, C_MINT, C_GOLD, 0, 0,
        "Sa coquille spirale est plus dure que l'acier."),

    [SP_LAPINOU] = S1("Lapinou", T_NORMAL, NO, 55, 55, 45, 35, 45, 70, 190, 56, 25, SP_LAPINOX, P_BIPED, 149, 1, C_WHITE, C_PINK, 0, 0,
        "Il bondit de joie a longueur de journee."),
    [SP_LAPINOX] = S1("Lapinox", T_NORMAL, T_ESPRIT, 80, 85, 65, 70, 75, 105, 75, 168, 0, 0, P_BIPED, 149, 3, C_WHITE, C_PURPLE, 0, 0,
        "Ses oreilles captent les pensees."),

    [SP_RAINETTE] = S1("Rainette", T_EAU, T_PLANTE, 45, 45, 40, 55, 45, 60, 190, 60, 27, SP_CRAPAUDOR, P_FISH, 151, 1, C_LIME, C_YELLOW, 0, 0,
        "Elle chante les soirs de pluie."),
    [SP_CRAPAUDOR] = S1("Crapaudor", T_EAU, T_PLANTE, 75, 70, 65, 85, 70, 80, 75, 165, 0, 0, P_FISH, 151, 3, C_GREEN, C_GOLD, 0, 0,
        "Un nenuphar geant pousse sur son dos."),

    [SP_DRAKELET] = S1("Drakelet", T_VENT, NO, 45, 60, 45, 50, 45, 50, 45, 67, 30, SP_DRAKEON, P_DRAGON, 157, 1, C_TEAL, C_GOLD, 0, 0,
        "Un petit dragon tres rare et timide."),
    [SP_DRAKEON] = S1("Drakeon", T_VENT, NO, 65, 85, 65, 70, 65, 70, 45, 144, 55, SP_DRAKARION, P_DRAGON, 157, 2, C_TEAL, C_GOLD, M_CROC_DRAGON, 40,
        "Ses ecailles changent de couleur au soleil."),
    [SP_DRAKARION] = S1("Drakarion", T_VENT, T_FEU, 91, 134, 95, 100, 100, 80, 45, 250, 0, 0, P_DRAGON, 157, 3, C_TEAL, C_GOLD, 0, 0,
        "Il fait le tour du monde en une journee."),

    [SP_FOSSILIX] = S1("Fossilix", T_ROCHE, T_EAU, 35, 40, 100, 90, 55, 35, 45, 71, 40, SP_AMMONOR, P_CRAB, 163, 1, C_TAN, C_TEAL, 0, 0,
        "Une bestiole d'avant, revenue d'un fossile."),
    [SP_AMMONOR] = S1("Ammonor", T_ROCHE, T_EAU, 70, 60, 125, 115, 70, 55, 45, 173, 0, 0, P_CRAB, 163, 3, C_TAN, C_TEAL, 0, 0,
        "Elle nageait dans les mers anciennes."),

    [SP_AURORAX] = S1("Aurorax", T_ESPRIT, T_FEU, 100, 110, 90, 130, 110, 100, 3, 255, 0, 0, P_BIRD, 167, 3, C_GOLD, C_PINK, M_ECLAT_AURORE, 1,
        "L'oiseau de l'aube. Il nait du premier rayon."),
    [SP_ZEPHYRION] = S1("Zephyrion", T_VENT, T_GLACE, 90, 85, 100, 125, 125, 85, 3, 255, 0, 0, P_DRAGON, 173, 3, C_ICE, C_SKY, M_SOUFFLE_BOREAL, 1,
        "Le gardien des vents du nord."),
    [SP_TECTONOR] = S1("Tectonor", T_ROCHE, T_METAL, 100, 130, 130, 70, 90, 60, 3, 255, 0, 0, P_GOLEM, 179, 3, C_GOLD, C_SLATE, M_FAILLE, 1,
        "On dit qu'il a souleve les montagnes."),
    [SP_NOCTALIS] = S1("Noctalis", T_OMBRE, T_ESPRIT, 100, 100, 100, 100, 100, 100, 3, 255, 0, 0, P_GHOST, 181, 3, C_NAVY, C_GOLD, M_NUIT_ETERNELLE, 1,
        "Personne ne l'a vu en plein jour."),
};

const int nb_species = SP_COUNT;

/* ---- Stats --------------------------------------------------------------- */

static int iv(const mon_t *m, int stat)
{
    return ((m->ivs >> (stat * 2)) & 3) * 3;   /* 0..9 */
}

int mon_maxhp(const mon_t *m)
{
    const species_t *s = &species[m->sp];
    return (2 * s->hp + iv(m, 5)) * m->lv / 100 + m->lv + 10;
}

int mon_stat(const mon_t *m, int stat)
{
    const species_t *s = &species[m->sp];
    static const uint8_t off[] = { 0, 1, 2, 3, 4 };
    const uint8_t *b = &s->atk;
    int base = b[off[stat]];
    return (2 * base + iv(m, stat)) * m->lv / 100 + 5;
}

/* Courbe d'expérience unique : n^3 (un peu adoucie aux bas niveaux) */
uint32_t xp_for_level(int lv)
{
    if (lv <= 1)
        return 0;
    uint32_t n = (uint32_t)lv;
    return n * n * n * 4 / 5;
}

void mon_heal(mon_t *m)
{
    m->hp = mon_maxhp(m);
    m->status = ST_OK;
    m->sleep = 0;
    for (int i = 0; i < 4; i++)
        m->pp[i] = m->mv[i] ? move_maxpp(m->mv[i]) : 0;
}

void mon_create(mon_t *m, int sp, int lv, uint32_t seed)
{
    uint8_t lm[24];
    for (int i = 0; i < (int)sizeof *m; i++)
        ((uint8_t *)m)[i] = 0;
    m->sp = sp;
    m->lv = lv;
    m->ivs = (uint16_t)(seed & 0xFFFF);
    m->xp = xp_for_level(lv);
    /* les 4 dernières attaques apprises */
    int n = learnset(sp, 1, lv, lm, 24);
    int first = n > 4 ? n - 4 : 0;
    for (int i = 0; i < 4 && first + i < n; i++)
        m->mv[i] = lm[first + i];
    mon_heal(m);
}

/* ---- Objets -------------------------------------------------------------- */

const item_def_t items[IT_COUNT] = {
    [IT_NONE]          = { "---", 0, IK_KEY, 0, 0, "" },
    [IT_BOCAL]         = { "Bocal", 200, IK_BALL, 2, 0, "Un bocal pour capturer une bestiole." },
    [IT_SUPER_BOCAL]   = { "Super Bocal", 600, IK_BALL, 3, 2, "Un bocal plus solide." },
    [IT_HYPER_BOCAL]   = { "Hyper Bocal", 1200, IK_BALL, 4, 5, "Un bocal tres performant." },
    [IT_BOCAL_DORE]    = { "Bocal Dore", 0, IK_BALL, 255, 99, "Capture a coup sur." },
    [IT_TISANE]        = { "Tisane", 300, IK_HEAL, 20, 0, "Rend 20 PV." },
    [IT_SUPER_TISANE]  = { "Super Tisane", 700, IK_HEAL, 60, 1, "Rend 60 PV." },
    [IT_GRANDE_TISANE] = { "Grande Tisane", 1200, IK_HEAL, 150, 4, "Rend 150 PV." },
    [IT_ELIXIR]        = { "Elixir", 2500, IK_HEAL, 255, 6, "Rend tous les PV et soigne." },
    [IT_ANTIDOTE]      = { "Antidote", 100, IK_CURE, ST_POISON, 0, "Soigne le poison." },
    [IT_POMMADE]       = { "Pommade", 250, IK_CURE, ST_BRULE, 0, "Soigne une brulure." },
    [IT_DEGIVRANT]     = { "Degivrant", 250, IK_CURE, ST_GEL, 1, "Degele une bestiole." },
    [IT_REVEIL]        = { "Reveil", 250, IK_CURE, ST_SOMMEIL, 1, "Reveille une bestiole." },
    [IT_BAUME]         = { "Baume", 200, IK_CURE, ST_PARA, 0, "Soigne la paralysie." },
    [IT_REMEDE]        = { "Remede", 600, IK_CURE, 0, 3, "Soigne tous les statuts." },
    [IT_PLUME]         = { "Plume", 1500, IK_REVIVE, 50, 2, "Ranime une bestiole K.O." },
    [IT_GRANDE_PLUME]  = { "Grande Plume", 0, IK_REVIVE, 100, 99, "Ranime avec tous ses PV." },
    [IT_HUILE]         = { "Huile", 1000, IK_PP, 10, 4, "Rend 10 PP a chaque attaque." },
    [IT_BONBON]        = { "Bonbon Magique", 0, IK_LEVEL, 1, 99, "Fait monter d'un niveau." },
    [IT_PARFUM]        = { "Parfum", 350, IK_REPEL, 100, 1, "Eloigne les bestioles 100 pas." },
    [IT_SUPER_PARFUM]  = { "Super Parfum", 500, IK_REPEL, 200, 4, "Eloigne les bestioles 200 pas." },
    [IT_FIL]           = { "Fil d'Ariane", 550, IK_ESCAPE, 0, 1, "Ramene a la derniere auberge." },
    [IT_PIERRE_FEU]    = { "Pierre Feu", 0, IK_STONE, T_FEU, 99, "Fait evoluer certaines bestioles." },
    [IT_PIERRE_EAU]    = { "Pierre Eau", 0, IK_STONE, T_EAU, 99, "Fait evoluer certaines bestioles." },
    [IT_PIERRE_FOUDRE] = { "Pierre Foudre", 0, IK_STONE, T_FOUDRE, 99, "Fait evoluer certaines bestioles." },
    [IT_PIERRE_LUNE]   = { "Pierre Lune", 0, IK_STONE, T_ESPRIT, 99, "Fait evoluer certaines bestioles." },
    [IT_HACHETTE]      = { "Hachette", 0, IK_KEY, 0, 99, "Coupe les petits arbres (A devant)." },
    [IT_LANTERNE]      = { "Lanterne", 0, IK_KEY, 0, 99, "Eclaire les grottes sombres." },
    [IT_PIOCHE]        = { "Pioche", 0, IK_KEY, 0, 99, "Brise les rochers fendus (A devant)." },
    [IT_BOUEE]         = { "Bouee", 0, IK_KEY, 0, 99, "Pour nager (A face a l'eau)." },
    [IT_CRAMPONS]      = { "Crampons", 0, IK_KEY, 0, 99, "Pour ne plus glisser sur la glace." },
    [IT_PASSE]         = { "Passe Ligue", 0, IK_KEY, 0, 99, "Ouvre les portes de la Ligue." },
};

/* ---- Dresseurs ----------------------------------------------------------- */

const char *const tclass_name[TC_COUNT] = {
    "Gamin", "Fillette", "Randonneur", "Nageuse", "Pecheur", "Savant",
    "Rodeur", "Rodeuse", "Maitre", "Maitresse", "Rival", "Elite",
    "Champion", "Skieuse", "Pilote", "Mystique", "Chef Rodeur", "Dresseur"
};

const uint8_t tclass_look[TC_COUNT] = {
    LOOK_KID, LOOK_GIRL, LOOK_HIKER, LOOK_SWIM, LOOK_FISHER, LOOK_SCIENT,
    LOOK_RODEUR, LOOK_RODEUR, LOOK_MASTER, LOOK_MASTER2, LOOK_RIVAL, LOOK_MYSTIC,
    LOOK_RIVAL, LOOK_SKIER, LOOK_PILOT, LOOK_MYSTIC, LOOK_BOSS, LOOK_PLAYER2
};

const uint8_t tclass_pay[TC_COUNT] = {
    10, 10, 20, 15, 20, 30, 25, 25, 80, 80, 40, 100, 120, 20, 30, 30, 60, 25
};

#define T1(c, n, l, a, b) { c, n, 1, { { a, b } }, l }
#define T2(c, n, l, a, b, d, e) { c, n, 2, { { a, b }, { d, e } }, l }
#define T3(c, n, l, a, b, d, e, f, g) { c, n, 3, { { a, b }, { d, e }, { f, g } }, l }
#define T4(c, n, l, a, b, d, e, f, g, h, i) { c, n, 4, { { a, b }, { d, e }, { f, g }, { h, i } }, l }
#define T5(c, n, l, a, b, d, e, f, g, h, i, j, k) { c, n, 5, { { a, b }, { d, e }, { f, g }, { h, i }, { j, k } }, l }
#define T6(c, n, l, a, b, d, e, f, g, h, i, j, k, o, p) { c, n, 6, { { a, b }, { d, e }, { f, g }, { h, i }, { j, k }, { o, p } }, l }

const trainer_t trainers[] = {
    /* 0..3 : Route 1 */
    [0] = T2(TC_GAMIN, "Leo", "Oh non ! Mes bestioles !", SP_MULOT, 3, SP_PIAF, 3),
    [1] = T1(TC_FILLETTE, "Ana", "Tu es plus fort que moi...", SP_CHENILLOU, 5),
    [2] = T2(TC_GAMIN, "Hugo", "J'aurais du prendre un bocal...", SP_PIAF, 4, SP_LAPINOU, 4),
    /* 4..7 : Route 2 */
    [4] = T2(TC_RANDONNEUR, "Marcel", "Ma randonnee s'arrete ici.", SP_CAILLOU, 7, SP_FOUISSE, 8),
    [5] = T3(TC_FILLETTE, "Lili", "Mes jolies bestioles...", SP_FLEURETTE, 7, SP_LAPINOU, 7, SP_CHENILLOU, 6),
    [6] = T2(TC_PECHEUR, "Gaston", "Ca ne mord pas aujourd'hui.", SP_GLUON, 9, SP_RAINETTE, 9),
    /* 8..13 : Bois Murmure */
    [8]  = T3(TC_GAMIN, "Theo", "Les insectes, c'est la vie !", SP_CHENILLOU, 9, SP_COCOUF, 10, SP_BOURDIN, 10),
    [9]  = T2(TC_FILLETTE, "Mila", "Le bois est plein de surprises.", SP_CHAMPI, 11, SP_FLEURETTE, 11),
    [10] = T2(TC_RODEUR, "Sbire", "Les Rodeurs reviendront !", SP_NOCTULE, 11, SP_VIPEREAU, 11),
    [11] = T2(TC_RODEUSE, "Sbire", "Pfff, quelle plaie, ce gamin.", SP_SPECTREL, 12, SP_MULOT, 12),
    [12] = T3(TC_SAVANT, "Prosper", "Fascinant ! Quelle strategie.", SP_ETINCEL, 11, SP_FERRAILLE, 11, SP_GLUON, 12),
    [13] = T2(TC_DRESSEUR, "Cyril", "Tu iras loin, toi.", SP_RAPACE, 13, SP_RATOR, 12),
    /* 14..19 : Port-Ruisseau et Route 3 */
    [14] = T2(TC_PECHEUR, "Yves", "Mes prises se sont sauvees !", SP_PINCETTE, 15, SP_GLUON, 15),
    [15] = T3(TC_NAGEUSE, "Lou", "Je retourne nager.", SP_RAINETTE, 15, SP_MEDULINE, 16, SP_GOUTTIN, 15),
    [16] = T3(TC_RANDONNEUR, "Bernard", "Ouf, quel combat.", SP_CAILLOU, 17, SP_SABLON, 17, SP_FOUISSE, 18),
    [17] = T2(TC_DRESSEUR, "Nina", "Bravo !", SP_LAPINOU, 18, SP_PIAF, 18),
    [18] = T3(TC_GAMIN, "Remi", "Je vais dire a ma maman !", SP_BOURDIN, 17, SP_MULOT, 18, SP_ETINCEL, 18),
    [19] = T2(TC_SAVANT, "Edgar", "Mes calculs etaient faux.", SP_FERRAILLE, 19, SP_ROBOTIX, 21),
    /* 20..25 : Grotte Echo */
    [20] = T3(TC_RANDONNEUR, "Paul", "La grotte est a toi.", SP_ROCABIL, 21, SP_FOUISSE, 20, SP_NOCTULE, 20),
    [21] = T2(TC_MYSTIQUE, "Selene", "Les esprits m'avaient prevenue.", SP_SPECTREL, 21, SP_LUCINE, 22),
    [22] = T3(TC_RANDONNEUR, "Jacques", "Je vais faire une pause.", SP_CAILLOU, 22, SP_SABLON, 22, SP_COLIMOU, 22),
    [23] = T2(TC_SAVANT, "Ida", "Je dois revoir ma these.", SP_ETINCEL, 23, SP_COFFROU, 23),
    /* 26..31 : Route 4 et Mont Givre */
    [26] = T3(TC_SKIEUSE, "Neige", "Je glisse vers la defaite...", SP_FLOCONNE, 26, SP_PINGOUILLE, 26, SP_YETINOU, 27),
    [27] = T2(TC_RANDONNEUR, "Andre", "Le sommet est encore loin.", SP_ROCABIL, 27, SP_FOUISSOR, 28),
    [28] = T3(TC_SKIEUSE, "Alba", "Brrr, j'ai froid.", SP_PINGOUILLE, 28, SP_FLOCONNE, 28, SP_CUMULO, 28),
    [29] = T2(TC_DRESSEUR, "Victor", "Tu as du talent.", SP_FRELONIX, 28, SP_VOLTARO, 29),
    [30] = T3(TC_MYSTIQUE, "Ombeline", "La glace m'a trahie.", SP_OMBRAGE, 29, SP_GIVRELLE, 30, SP_PSYLIS, 29),
    [31] = T2(TC_RANDONNEUR, "Hector", "Je redescends.", SP_YETINOU, 30, SP_BLIZZARO, 32),
    /* 32..37 : Lac Miroir */
    [32] = T3(TC_NAGEUSE, "Marine", "L'eau est trop froide.", SP_MEDULINE, 31, SP_PINCETTE, 31, SP_ANGUILEC, 32),
    [33] = T2(TC_PECHEUR, "Loic", "Ma ligne est cassee.", SP_ANGUILEC, 32, SP_CARAPINCE, 33),
    [34] = T3(TC_NAGEUSE, "Coralie", "Je coule !", SP_RAINETTE, 32, SP_GLUTANTE, 33, SP_MEDUSIA, 33),
    [35] = T2(TC_NAGEUSE, "Ondin", "Tu nages tres bien.", SP_TORRENTIN, 33, SP_EMPINGO, 34),
    /* 38..45 : Volcan (Rodeurs) */
    [38] = T3(TC_RODEUR, "Sbire", "La chaleur me tape sur la tete.", SP_MAGMOU, 33, SP_NOCTULE, 33, SP_VIPEREINE, 34),
    [39] = T3(TC_RODEUSE, "Sbire", "Notre chef va me gronder.", SP_FEUFOLLET, 34, SP_SPECTREL, 34, SP_RATOR, 35),
    [40] = T2(TC_RODEUR, "Sbire", "Tu ne peux pas nous arreter !", SP_VOLCANOR, 35, SP_VAMPIRELLE, 35),
    [41] = T3(TC_SAVANT, "Ignace", "Le magma m'a distrait.", SP_MAGMOU, 34, SP_ROBOTIX, 35, SP_BRASILLON, 35),
    /* 46..51 : Route 5 */
    [46] = T3(TC_PILOTE, "Gus", "Atterrissage force !", SP_RAPACE, 37, SP_CUMULO, 37, SP_NIMBUS, 38),
    [47] = T2(TC_PILOTE, "Elsa", "Je perds de l'altitude.", SP_AQUILON, 38, SP_VAMPIRELLE, 38),
    [48] = T3(TC_DRESSEUR, "Max", "Tu es pret pour la Ligue.", SP_DRAKELET, 37, SP_VOLTARO, 38, SP_CACTOR, 38),
    [49] = T3(TC_MYSTIQUE, "Aube", "Le ciel est de ton cote.", SP_PSYLIS, 38, SP_PAPILUME, 38, SP_FLORABELLE, 39),
    /* 52..59 : Tour Sombre */
    [52] = T3(TC_RODEUR, "Sbire", "Le patron va etre furieux.", SP_VAMPIRELLE, 40, SP_VIPEREINE, 40, SP_GLUTANTE, 40),
    [53] = T3(TC_RODEUSE, "Sbire", "Ce n'est pas juste !", SP_OMBRAGE, 41, SP_COFFROU, 41, SP_BRASILLON, 41),
    [54] = T4(TC_RODEUR, "Sbire", "Arrete-toi ici !", SP_NIMBUS, 41, SP_FRELONIX, 41, SP_VOLCANOR, 41, SP_RATOR, 42),
    [55] = T3(TC_RODEUSE, "Sbire", "Morgane va s'occuper de toi.", SP_CAUCHEMAR, 42, SP_VAMPIRELLE, 42, SP_VIPEREINE, 42),
    [56] = T3(TC_SAVANT, "Docteur Vil", "Mes experiences...", SP_TITANOX, 42, SP_GLUTANTE, 42, SP_COFFROU, 43),
    /* 60..69 : Col des Braves */
    [60] = T4(TC_DRESSEUR, "Romain", "La Ligue t'attend.", SP_AQUILON, 46, SP_CARAPINCE, 46, SP_VOLTARO, 46, SP_CACTOR, 47),
    [61] = T4(TC_DRESSEUR, "Clara", "Tu es vraiment fort.", SP_FLORABELLE, 46, SP_MEDUSIA, 46, SP_BLIZZARO, 47, SP_ORACLYS, 47),
    [62] = T4(TC_RANDONNEUR, "Gaspard", "Quelle puissance !", SP_MONTAGOR, 47, SP_DUNOR, 46, SP_FOUISSOR, 46, SP_SPIRALOR, 47),
    [63] = T5(TC_MYSTIQUE, "Iris", "Le destin t'a choisi.", SP_CAUCHEMAR, 47, SP_ORACLYS, 47, SP_GIVRELLE, 47, SP_LAPINOX, 47, SP_BRASILLON, 48),
    [64] = T5(TC_DRESSEUR, "Hector", "Je m'incline.", SP_DRAKEON, 48, SP_TITANOX, 48, SP_ANGUITOR, 48, SP_VOLCANOR, 48, SP_FRELONIX, 48),
    /* 70..79 : divers */
    [70] = T2(TC_GAMIN, "Noe", "Je m'entraine encore.", SP_MULOT, 12, SP_ETINCEL, 13),
    [71] = T3(TC_FILLETTE, "Zoe", "Mes bestioles sont fatiguees.", SP_LAPINOU, 24, SP_FLEURETTE, 24, SP_CUMULO, 25),
    [72] = T3(TC_PECHEUR, "Firmin", "Un jour, j'attraperai le grand.", SP_ANGUILEC, 26, SP_PINCETTE, 25, SP_GLUON, 25),
    [73] = T3(TC_SAVANT, "Celeste", "Les astres m'ont menti.", SP_LUCINE, 36, SP_NIMBUS, 37, SP_TITANOX, 37),

    /* 80..95 : apprentis des dojos (2 par dojo) */
    [80] = T1(TC_RANDONNEUR, "Pierre", "Solide comme un roc... ou pas.", SP_CAILLOU, 9),
    [81] = T2(TC_GAMIN, "Lucas", "Le Maitre va te battre !", SP_SABLON, 9, SP_FOUISSE, 10),
    [82] = T2(TC_NAGEUSE, "Perle", "Plouf !", SP_GLUON, 15, SP_RAINETTE, 16),
    [83] = T2(TC_PECHEUR, "Jules", "Tu as la vague avec toi.", SP_PINCETTE, 16, SP_GOUTTIN, 16),
    [84] = T2(TC_SAVANT, "Volta", "Court-circuit !", SP_ETINCEL, 21, SP_FERRAILLE, 21),
    [85] = T2(TC_SAVANT, "Ampere", "Mes circuits ont fondu.", SP_FERRAILLE, 22, SP_ANGUILEC, 22),
    [86] = T2(TC_SKIEUSE, "Givre", "Je fonds de honte.", SP_FLOCONNE, 29, SP_PINGOUILLE, 29),
    [87] = T2(TC_SKIEUSE, "Banquise", "Trop chaud pour moi.", SP_YETINOU, 30, SP_FLOCONNE, 30),
    [88] = T2(TC_DRESSEUR, "Cendre", "Je suis grille.", SP_MAGMOU, 34, SP_FEUFOLLET, 34),
    [89] = T2(TC_DRESSEUR, "Pyra", "Ma flamme s'eteint.", SP_FLAMBEAU, 35, SP_MAGMOU, 35),
    [90] = T2(TC_PILOTE, "Zephir", "Trou d'air !", SP_RAPACE, 38, SP_CUMULO, 38),
    [91] = T2(TC_PILOTE, "Alize", "Le vent a tourne.", SP_NIMBUS, 39, SP_RAPACE, 39),
    [92] = T2(TC_MYSTIQUE, "Sombre", "Les tenebres m'abandonnent.", SP_OMBRAGE, 41, SP_NOCTULE, 41),
    [93] = T2(TC_MYSTIQUE, "Nyx", "La nuit tombe sur moi.", SP_VIPEREINE, 42, SP_SPECTREL, 42),
    [94] = T2(TC_MYSTIQUE, "Psyche", "Je n'avais pas prevu ca.", SP_PSYLIS, 44, SP_LUCINE, 44),
    [95] = T2(TC_MYSTIQUE, "Aura", "Ton esprit est fort.", SP_FLORABELLE, 45, SP_MEDULINE, 45),

    /* 96..103 : les huit maîtres */
    [96]  = T3(TC_MAITRE, "Brique", "Tu as l'Ecusson Galet. Bravo !", SP_CAILLOU, 11, SP_SABLON, 12, SP_ROCABIL, 14),
    [97]  = T3(TC_MAITRESSE, "Neree", "L'Ecusson Vague est a toi.", SP_GLUON, 18, SP_PINCETTE, 18, SP_MEDULINE, 20),
    [98]  = T4(TC_MAITRE, "Ferrand", "Prends l'Ecusson Dynamo.", SP_ETINCEL, 23, SP_FERRAILLE, 23, SP_ROBOTIX, 25, SP_VOLTARO, 27),
    [99]  = T4(TC_MAITRESSE, "Hiverne", "L'Ecusson Givre te revient.", SP_FLOCONNE, 30, SP_PINGOUILLE, 31, SP_YETINOU, 32, SP_GIVRELLE, 34),
    [100] = T4(TC_MAITRE, "Ardent", "L'Ecusson Braise, tu l'as merite.", SP_MAGMOU, 35, SP_FEUFOLLET, 35, SP_BRASILLON, 37, SP_VOLCANOR, 39),
    [101] = T4(TC_MAITRESSE, "Brise", "L'Ecusson Plume s'envole vers toi.", SP_RAPACE, 39, SP_NIMBUS, 40, SP_VAMPIRELLE, 41, SP_AQUILON, 43),
    [102] = T5(TC_MAITRE, "Corbin", "L'Ecusson Nuit... prends-le.", SP_OMBRAGE, 42, SP_VIPEREINE, 43, SP_GLUTANTE, 43, SP_VAMPIRELLE, 43, SP_CAUCHEMAR, 45),
    [103] = T5(TC_MAITRESSE, "Sibylle", "L'Ecusson Astre. Ton destin t'attend.", SP_PSYLIS, 45, SP_FLORABELLE, 46, SP_MEDUSIA, 46, SP_LAPINOX, 47, SP_ORACLYS, 49),

    /* 104..106 : élites */
    [104] = T5(TC_ELITE, "Vesper", "Les ombres saluent ta victoire.", SP_VAMPIRELLE, 50, SP_CAUCHEMAR, 51, SP_ABYSSAURE, 51, SP_COFFROU, 50, SP_BRASILLON, 52),
    [105] = T5(TC_ELITE, "Titan", "Je suis ebranle.", SP_MONTAGOR, 51, SP_FOUISSOR, 51, SP_CARAPINCE, 52, SP_SPIRALOR, 52, SP_TITANOX, 53),
    [106] = T5(TC_ELITE, "Aria", "Le vent porte ton nom.", SP_EMPINGO, 52, SP_NIMBUS, 52, SP_BLIZZARO, 53, SP_ORACLYS, 53, SP_DRAKARION, 55),

    /* 108..122 : Basile, 5 combats x 3 (starter du joueur : Brindille, Braisou, Gouttin) */
    [108] = T1(TC_RIVAL, "Basile", "Quoi ? J'ai perdu ?! La prochaine fois...", SP_BRAISOU, 5),
    [109] = T1(TC_RIVAL, "Basile", "Quoi ? J'ai perdu ?! La prochaine fois...", SP_GOUTTIN, 5),
    [110] = T1(TC_RIVAL, "Basile", "Quoi ? J'ai perdu ?! La prochaine fois...", SP_BRINDILLE, 5),
    [111] = T3(TC_RIVAL, "Basile", "Tu progresses vite... moi aussi !", SP_RAPACE, 17, SP_MULOT, 16, SP_FLAMBEAU, 20),
    [112] = T3(TC_RIVAL, "Basile", "Tu progresses vite... moi aussi !", SP_RAPACE, 17, SP_MULOT, 16, SP_TORRENTIN, 20),
    [113] = T3(TC_RIVAL, "Basile", "Tu progresses vite... moi aussi !", SP_RAPACE, 17, SP_MULOT, 16, SP_RAMURE, 20),
    [114] = T4(TC_RIVAL, "Basile", "Grr. Je ne lacherai rien.", SP_RAPACE, 29, SP_ETINCEL, 28, SP_CHAMPI, 28, SP_FLAMBEAU, 31),
    [115] = T4(TC_RIVAL, "Basile", "Grr. Je ne lacherai rien.", SP_RAPACE, 29, SP_ETINCEL, 28, SP_CHAMPI, 28, SP_TORRENTIN, 31),
    [116] = T4(TC_RIVAL, "Basile", "Grr. Je ne lacherai rien.", SP_RAPACE, 29, SP_ETINCEL, 28, SP_CHAMPI, 28, SP_RAMURE, 31),
    [117] = T5(TC_RIVAL, "Basile", "Tu es vraiment devenu fort.", SP_AQUILON, 44, SP_VOLTARO, 44, SP_CHAMPIGNARD, 44, SP_DRAKEON, 45, SP_PYRODRAC, 47),
    [118] = T5(TC_RIVAL, "Basile", "Tu es vraiment devenu fort.", SP_AQUILON, 44, SP_VOLTARO, 44, SP_CHAMPIGNARD, 44, SP_DRAKEON, 45, SP_ABYSSAURE, 47),
    [119] = T5(TC_RIVAL, "Basile", "Tu es vraiment devenu fort.", SP_AQUILON, 44, SP_VOLTARO, 44, SP_CHAMPIGNARD, 44, SP_DRAKEON, 45, SP_SYLVESTRE, 47),
    [120] = T6(TC_CHAMPION, "Basile", "Tu es le nouveau Champion. Bravo, vraiment.", SP_AQUILON, 55, SP_VOLTARO, 55, SP_CHAMPIGNARD, 55, SP_MONTAGOR, 55, SP_DRAKARION, 56, SP_PYRODRAC, 58),
    [121] = T6(TC_CHAMPION, "Basile", "Tu es le nouveau Champion. Bravo, vraiment.", SP_AQUILON, 55, SP_VOLTARO, 55, SP_CHAMPIGNARD, 55, SP_MONTAGOR, 55, SP_DRAKARION, 56, SP_ABYSSAURE, 58),
    [122] = T6(TC_CHAMPION, "Basile", "Tu es le nouveau Champion. Bravo, vraiment.", SP_AQUILON, 55, SP_VOLTARO, 55, SP_CHAMPIGNARD, 55, SP_MONTAGOR, 55, SP_DRAKARION, 56, SP_SYLVESTRE, 58),

    /* 124..126 : chefs des Rodeurs */
    [124] = T3(TC_CHEF, "Grimaud", "Les Rodeurs n'ont pas dit leur dernier mot !", SP_NOCTULE, 13, SP_VIPEREAU, 14, SP_SPECTREL, 15),
    [125] = T4(TC_CHEF, "Grimaud", "Encore toi ! Morgane saura quoi faire.", SP_VAMPIRELLE, 36, SP_VOLCANOR, 36, SP_VIPEREINE, 37, SP_OMBRAGE, 37),
    [126] = T5(TC_CHEF, "Morgane", "Impossible... Les Rodeurs sont finis.", SP_CAUCHEMAR, 44, SP_GLUTANTE, 43, SP_TITANOX, 44, SP_VAMPIRELLE, 44, SP_ABYSSAURE, 46),
};

const int nb_trainers = sizeof trainers / sizeof trainers[0];
