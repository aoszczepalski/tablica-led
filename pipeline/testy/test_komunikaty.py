"""Testy komunikatow prasowych bankow (pipeline/zrodla/komunikaty.py) i ich wpiecia w kalendarz (kalendarz_auto.zastosuj_komunikat).
Fixtury ZMYSLONE (daty i stopy wymyslone do testow), w ukladzie prawdziwych odpowiedzi: kanaly RSS i strony odczytane
5.12.2026 (docs/03_dane.md, "Komunikaty banków"). Bez sieci."""
import unittest
from datetime import timedelta

from pipeline import kalendarz_auto as auto
from pipeline import okna_otwarcia
from pipeline.siec import BladZrodla
from pipeline.stan import Stan
from pipeline.testy.test_kalendarz_auto import EBC, FOMC, Przebieg, SiecFix, poz, stan_ze_stopa, t
from pipeline.zrodla import komunikaty as k

BOE = poz("boe", "2026-12-17", "12:00", "Europe/London", kraj="GB", etykieta="BOE", rodzaj="bank", wartosc="stopy:GB:bank:st:0")


# ---------- fixtury w ukladzie prawdziwych odpowiedzi ----------

def rss(*pozycje):
    """Kanal RSS: pozycje (tytul, adres, pubDate) jak w kanale Fed (CDATA, kategoria)."""
    wiersze = "".join(
        f"<item><title>{tyt}</title><link><![CDATA[{adr}]]></link><guid><![CDATA[{adr}]]></guid>"
        f"<description><![CDATA[{tyt}]]></description><category>Monetary Policy</category>"
        f"<pubDate><![CDATA[{czas}]]></pubDate></item>" for tyt, adr, czas in pozycje)
    return ('﻿<?xml version="1.0" encoding="utf-8" ?>\n<rss version="2.0"><channel><title>FRB: Press Release - Monetary Policy</title>'
            f"<link>https://example.invalid/</link>{wiersze}</channel></rss>")


def fed_strona(data_tekst, zdanie, tytul="Federal Reserve issues FOMC statement"):
    return ("<html><head><script>var x = 'October 1, 2000 Federal Reserve issues FOMC statement';</script></head><body>"
            "<p>Please enable JavaScript if it is disabled in your browser.</p>"
            f'<p class="article__time">{data_tekst}</p><h3 class="title"><em>{tytul}</em></h3>'
            '<p class="releaseTime">For release at 2:00 p.m. EST</p><div><p>The Federal Open Market Committee approved the '
            f"following statement for release by a 10 &ndash; 2 vote:</p><p>The Committee decided to {zdanie}, in support of "
            "the dual mandate.</p><p>Economic activity is expanding.</p></div></body></html>")


FED_ADRES = "https://www.federalreserve.gov/newsevents/pressreleases/monetary20261209a.htm"
FED_ZDANIE_BEZ = "maintain the target range for the federal funds rate at 3-3/4 to 4 percent"


def fed_kanal(adres=FED_ADRES, czas="Wed, 09 Dec 2026 19:00:00 GMT", tytul="Federal Reserve issues FOMC statement"):
    return rss(("Minutes of the Federal Open Market Committee, October 27-28, 2026",
                "https://www.federalreserve.gov/newsevents/pressreleases/monetary20261118a.htm", "Wed, 18 Nov 2026 19:00:00 GMT"),
               (tytul, adres, czas))


def ebc_kanal(adres="https://www.ecb.europa.eu//press/pr/date/2026/html/ecb.mp261217~1a2b3c4d5e.en.html",
              czas="Thu, 17 Dec 2026 14:15:00 +0100", tytul=" Monetary policy decisions "):
    return rss((" Boris Vujcic: Interview with Kurier", "https://www.ecb.europa.eu//press/inter/date/2026/html/ecb.in261216~aaa.en.html",
                "Wed, 16 Dec 2026 09:00:00 +0100"), (tytul, adres, czas))


def ebc_strona(data_tekst, zdanie):
    return ("<html><body><nav>Latest monetary policy press conference 17 December 2026</nav><main><div>PRESS RELEASE</div>"
            f"<h1>Monetary policy decisions</h1><div>{data_tekst}</div><p>The Governing Council today decided to keep the three key "
            "ECB interest rates unchanged.</p><h2>Key ECB interest rates</h2>"
            f"<p>{zdanie}</p><h2>Asset purchase programme</h2><p>The APP portfolio is declining.</p></main></body></html>")


EBC_BEZ = ("The interest rates on the deposit facility, the main refinancing operations and the marginal lending facility "
           "will remain unchanged at 2.50%, 2.65% and 2.90% respectively.")
EBC_PODWYZKA = ("Accordingly, the interest rates on the deposit facility, the main refinancing operations and the marginal "
                "lending facility will be increased to 2.75%, 2.90% and 3.15% respectively, with effect from 23 December 2026.")


def boe_kanal(czas="Thu, 17 Dec 2026 12:00:00 Z", tytul="Bank rate maintained at 3.75% - December 2026 Monetary Policy Summary and Minutes",
              adres="https://www.bankofengland.co.uk/monetary-policy-summary-and-minutes/2026/december-2026"):
    return ('<?xml version="1.0" encoding="utf-8"?><rss xmlns:a10="http://www.w3.org/2005/Atom" version="2.0"><channel><title>News</title>'
            '<item><guid isPermaLink="false">{AAA}</guid><link>https://www.bankofengland.co.uk/news/2026/december/jakis-wpis</link>'
            '<title>Inny wpis</title><description>x</description><pubDate>Fri, 18 Dec 2026 12:00:00 Z</pubDate></item>'
            f'<item><guid isPermaLink="false">{{BBB}}</guid><link>{adres}</link><title>{tytul}</title><description>d</description>'
            f"<pubDate>{czas}</pubDate></item></channel></rss>")


def boe_strona(data_tekst, zdanie):
    return ("<html><body><div>Cookie banner</div><p>Next meeting due: 4 February 2027 Monetary Policy Summary and minutes (PDF 0.2MB)</p>"
            f"<p>Published on {data_tekst}</p><h2>Monetary Policy Summary, December 2026</h2><p>At its meeting ending on 16 December "
            f"2026, the Monetary Policy Committee (MPC) {zdanie}</p><p>One member voted to reduce Bank Rate by 0.25 percentage points, "
            "to 3.5%.</p></body></html>")


BOE_BEZ = "voted by a majority of 8&ndash;1 to maintain Bank Rate at 3.75%."
BOE_PODWYZKA = "voted by a majority of 7&ndash;2 to increase Bank Rate by 0.25 percentage points, to 4%."

EBC_ADRES = "ecb.mp261217~1a2b3c4d5e"
BOE_ADRES = "monetary-policy-summary-and-minutes/2026/december-2026"


def siec_fed(zdanie=FED_ZDANIE_BEZ, data_tekst="December 9, 2026", **kanal):
    return SiecFix(("press_monetary.xml", fed_kanal(**kanal)), ("monetary20261209a", fed_strona(data_tekst, zdanie)))


def siec_ebc(zdanie=EBC_BEZ, data_tekst="17 December 2026", **kanal):
    return SiecFix(("rss/press.xml", ebc_kanal(**kanal)), (EBC_ADRES, ebc_strona(data_tekst, zdanie)))


def siec_boe(zdanie=BOE_BEZ, data_tekst="17 December 2026", **kanal):
    return SiecFix(("rss/news", boe_kanal(**kanal)), (BOE_ADRES, boe_strona(data_tekst, zdanie)))


class Parsery(unittest.TestCase):
    def test_fed_bez_zmian_obnizka_podwyzka_i_ulamki(self):
        przypadki = [
            (FED_ZDANIE_BEZ, 4.0),
            ("lower the target range for the federal funds rate by 1/4 percentage point to 3-1/2 to 3-3/4 percent", 3.75),
            ("raise the target range for the federal funds rate to 4 to 4-1/4 percent", 4.25),
            ("maintain the target range for the federal funds rate at 3&frac34; to 4 percent", 4.0),
            ("maintain the target range for the federal funds rate at 0 to 1/4 percent", 0.25),
        ]
        for zdanie, stopa in przypadki:
            with self.subTest(zdanie=zdanie):
                w = k.fed(siec_fed(zdanie), None)
                self.assertEqual((w["data"], w["stopa"]), ("2026-12-09", stopa))
                self.assertEqual(w["adres"], FED_ADRES)

    def test_fed_odrzuca_zle_komunikaty(self):
        zle = {
            "szerokosc przedzialu": siec_fed("maintain the target range for the federal funds rate at 3-1/2 to 4 percent"),
            "zdanie z innej tresci": siec_fed("hold the policy rate steady"),
            "data na stronie z innego dnia": siec_fed(data_tekst="October 28, 2026"),
            "data w kanale z innego dnia": siec_fed(czas="Tue, 08 Dec 2026 19:00:00 GMT"),
            "brak daty przy tytule (data tylko w skrypcie)": siec_fed(data_tekst="Wednesday"),
            "adres poza domena": siec_fed(adres="https://www.example.com/newsevents/pressreleases/monetary20261209a.htm"),
            "adres bez https": siec_fed(adres="http://www.federalreserve.gov/newsevents/pressreleases/monetary20261209a.htm"),
            "brak komunikatu FOMC w kanale": SiecFix(("press_monetary.xml", fed_kanal(tytul="Federal Reserve Board announces something"))),
            "uszkodzony kanal": SiecFix(("press_monetary.xml", "<html>Access Denied</html>")),
        }
        for opis, siec in zle.items():
            with self.subTest(opis), self.assertRaises(BladZrodla):
                k.fed(siec, None)

    def test_fed_wybiera_najnowszy_komunikat_a_nie_pierwszy_w_kanale(self):
        stary = ("Federal Reserve issues FOMC statement", "https://www.federalreserve.gov/newsevents/pressreleases/monetary20261028a.htm",
                 "Wed, 28 Oct 2026 18:00:00 GMT")
        nowy = ("Federal Reserve issues FOMC statement", FED_ADRES, "Wed, 09 Dec 2026 19:00:00 GMT")
        siec = SiecFix(("press_monetary.xml", rss(nowy, stary)), ("monetary20261209a", fed_strona("December 9, 2026", FED_ZDANIE_BEZ)))
        self.assertEqual(k.fed(siec, None)["data"], "2026-12-09")
        self.assertEqual(sum("monetary20261209a" in z for z in siec.zapytania), 1)

    def test_ebc_bez_zmian_podwyzka_i_podwojny_ukosnik_w_kanale(self):
        w = k.ebc(siec_ebc(), None)
        self.assertEqual((w["data"], w["stopa"]), ("2026-12-17", 2.5))
        self.assertNotIn("europa.eu//", w["adres"])
        self.assertEqual(k.ebc(siec_ebc(EBC_PODWYZKA), None)["stopa"], 2.75)

    def test_ebc_odrzuca_zle_komunikaty(self):
        zle = {
            "data na stronie z innego dnia": siec_ebc(data_tekst="29 October 2026"),
            "adres z innego dnia niz kanal": siec_ebc(czas="Wed, 16 Dec 2026 14:15:00 +0100"),
            "inne zdanie o stopach": siec_ebc("The interest rates will remain unchanged at 2.50%."),
            "stopy w zlej kolejnosci": siec_ebc(EBC_BEZ.replace("2.50%, 2.65% and 2.90%", "2.90%, 2.65% and 2.50%")),
            "adres poza domena": siec_ebc(adres="https://www.example.com//press/pr/date/2026/html/ecb.mp261217~1a2b3c4d5e.en.html"),
            "brak komunikatu w kanale": SiecFix(("rss/press.xml", ebc_kanal(tytul="Speech", adres="https://www.ecb.europa.eu//press/key/date/2026/html/ecb.sp261217~x.en.html"))),
        }
        for opis, siec in zle.items():
            with self.subTest(opis), self.assertRaises(BladZrodla):
                k.ebc(siec, None)

    def test_boe_bez_zmian_podwyzka_i_zdanie_mniejszosci_nie_myli(self):
        w = k.boe(siec_boe(), None)
        self.assertEqual((w["data"], w["stopa"]), ("2026-12-17", 3.75))  # nie 3.5 ze zdania o jednym czlonku
        podw = siec_boe(BOE_PODWYZKA, tytul="Bank rate increased to 4% - December 2026 Monetary Policy Summary and Minutes")
        self.assertEqual(k.boe(podw, None)["stopa"], 4.0)
        jednomyslnie = siec_boe("voted unanimously to reduce Bank Rate by 0.25 percentage points, to 3.5%.",
                                tytul="Bank rate decreased to 3.5% - December 2026 Monetary Policy Summary and Minutes")
        self.assertEqual(k.boe(jednomyslnie, None)["stopa"], 3.5)

    def test_boe_odrzuca_zle_komunikaty(self):
        zle = {
            "stopa na stronie rozna od tytulu": siec_boe(BOE_PODWYZKA),
            "data publikacji z innego dnia": siec_boe(data_tekst="05 November 2026"),
            "data w kanale z innego dnia": siec_boe(czas="Wed, 16 Dec 2026 12:00:00 Z"),
            "brak zdania o glosowaniu": siec_boe("met and discussed the outlook."),
            "adres poza domena": siec_boe(adres="https://example.com/monetary-policy-summary-and-minutes/2026/december-2026"),
        }
        for opis, siec in zle.items():
            with self.subTest(opis), self.assertRaises(BladZrodla):
                k.boe(siec, None)

    def test_tekst_strony_pomija_skrypty_i_znaczniki(self):
        self.assertEqual(k.tekst_strony("<p>A&nbsp;b</p><script>x()</script><!-- c --><b>c</b>"), "A b c")


class Sprawdzanie(unittest.TestCase):
    def test_zakres_data_i_odniesienie(self):
        from datetime import date
        dz = date(2026, 12, 17)
        sprawdz = auto.sprawdz_komunikat
        self.assertEqual(sprawdz({"data": "2026-12-17", "stopa": 2.5}, dz, 2.5), (2.5, None))
        self.assertEqual(sprawdz({"data": "2026-12-17", "stopa": 3.5}, dz, 2.5), (3.5, None))  # dokladnie +1 pp jeszcze wolno
        self.assertEqual(sprawdz({"data": "2026-12-17", "stopa": 3.6}, dz, 2.5), (None, "stopa poza zakresem"))
        self.assertEqual(sprawdz({"data": "2026-12-16", "stopa": 2.5}, dz, 2.5), (None, "inny dzien"))
        self.assertEqual(sprawdz({"data": "2026-12-17", "stopa": 2.5}, dz, None), (None, "brak stopy odniesienia"))


# ---------- wpiecie w kalendarz ----------

class WKalendarzu(unittest.TestCase):
    def przebieg(self, pozycja, teraz, stan, siec):
        return Przebieg(self, [pozycja], siec, teraz, stan=stan, klucz="")

    def test_ebc_bez_zmian_w_pierwszym_oknie_bez_czekania_6_dni(self):
        # EBC 17.12.2026 14:15 CET = 13:15Z. Stopy tablicy jeszcze sprzed decyzji (odczyt z 16.12, stopa 2.5).
        stan = stan_ze_stopa("DE", 2.5, "2026-12-16", "ebc_stopa")
        przed = self.przebieg(EBC, "2026-12-17T13:10:00Z", stan, siec_ebc())
        self.assertEqual(przed.zdarzenie("ebc")["pop"], "2.50")
        self.assertNotIn("wyn", przed.zdarzenie("ebc"))
        self.assertEqual(przed.siec.zapytania, [])  # przed terminem komunikat nie jest pytany
        po = self.przebieg(EBC, "2026-12-17T13:17:00Z", stan, siec_ebc())
        self.assertEqual((po.zdarzenie("ebc")["pop"], po.zdarzenie("ebc")["wyn"]), ("2.50", "2.50"))
        self.assertEqual(po.zdarzenie("ebc")["dzien"], "2026-12-17")
        self.assertEqual(po.uwagi, [])

    def test_ebc_podwyzka_wyn_z_komunikatu_a_stopy_jeszcze_stare(self):
        stan = stan_ze_stopa("DE", 2.5, "2026-12-16", "ebc_stopa")
        self.przebieg(EBC, "2026-12-17T13:10:00Z", stan, SiecFix())
        po = self.przebieg(EBC, "2026-12-17T13:17:00Z", stan, siec_ebc(EBC_PODWYZKA))
        self.assertEqual((po.zdarzenie("ebc")["pop"], po.zdarzenie("ebc")["wyn"]), ("2.50", "2.75"))
        self.assertEqual(po.uwagi, [])  # stopy jeszcze starej nie porownujemy

    def test_fed_obnizka_i_gorna_granica(self):
        # FOMC 9.12.2026 14:00 EST = 19:00Z; stopy: gorna granica 4.0 (NY Fed) sprzed decyzji.
        stan = stan_ze_stopa("US", 4.0, "2026-12-08", "nyfed")
        self.przebieg(FOMC, "2026-12-09T18:55:00Z", stan, SiecFix())
        zdanie = "lower the target range for the federal funds rate by 1/4 percentage point to 3-1/2 to 3-3/4 percent"
        po = self.przebieg(FOMC, "2026-12-09T19:02:00Z", stan, siec_fed(zdanie))
        self.assertEqual((po.zdarzenie("fomc")["pop"], po.zdarzenie("fomc")["wyn"]), ("4.00", "3.75"))

    def test_fed_bez_zmian_od_razu(self):
        stan = stan_ze_stopa("US", 4.0, "2026-12-08", "nyfed")
        self.przebieg(FOMC, "2026-12-09T18:55:00Z", stan, SiecFix())
        po = self.przebieg(FOMC, "2026-12-09T19:02:00Z", stan, siec_fed())
        self.assertEqual((po.zdarzenie("fomc")["pop"], po.zdarzenie("fomc")["wyn"]), ("4.00", "4.00"))

    def test_boe_podwyzka_i_bez_zmian(self):
        stan = stan_ze_stopa("GB", 3.75, "2026-12-16", "boe_stopa")
        self.przebieg(BOE, "2026-12-17T11:55:00Z", stan, SiecFix())
        po = self.przebieg(BOE, "2026-12-17T12:02:00Z", stan, siec_boe(BOE_PODWYZKA, tytul="Bank rate increased to 4% - December 2026 Monetary Policy Summary and Minutes"))
        self.assertEqual((po.zdarzenie("boe")["pop"], po.zdarzenie("boe")["wyn"]), ("3.75", "4.00"))
        bez = self.przebieg(BOE, "2026-12-17T12:02:00Z", stan_ze_stopa("GB", 3.75, "2026-12-16", "boe_stopa"), siec_boe())
        self.assertEqual(bez.zdarzenie("boe")["wyn"], "3.75")

    def test_komunikat_z_innego_dnia_odrzucony_i_zostaje_mechanizm_stop(self):
        # Kanal ma jeszcze komunikat z 16.12 (na stronie tez 16.12): inny dzien niz decyzja.
        siec = lambda: SiecFix(("rss/press.xml", ebc_kanal(czas="Wed, 16 Dec 2026 14:15:00 +0100",
                                                            adres="https://www.ecb.europa.eu//press/pr/date/2026/html/ecb.mp261216~1a2b3c4d5e.en.html")),
                               ("ecb.mp261216~1a2b3c4d5e", ebc_strona("16 December 2026", EBC_BEZ)))
        stan = stan_ze_stopa("DE", 2.5, "2026-12-16", "ebc_stopa")
        self.przebieg(EBC, "2026-12-17T13:10:00Z", stan, SiecFix())
        wczesnie = self.przebieg(EBC, "2026-12-17T13:17:00Z", stan, siec())
        self.assertNotIn("wyn", wczesnie.zdarzenie("ebc"))
        self.assertEqual(wczesnie.uwagi, [])  # w pierwszej godzinie komunikat po prostu jeszcze nie wyszedl
        # Stopy tymczasem odnotowaly zmiane (odczyt z dnia decyzji): WYN z dotychczasowego mechanizmu; po godzinie ostrzezenie bez liczb.
        stan_ze_stopa("DE", 2.25, "2026-12-17", "ebc_stopa", stan=stan)
        pozno = self.przebieg(EBC, "2026-12-17T14:30:00Z", stan, siec())
        self.assertEqual(pozno.zdarzenie("ebc")["wyn"], "2.25")
        ost = [u for u in pozno.uwagi if "komunikat banku odrzucony (inny dzien)" in u]
        self.assertEqual(len(ost), 1)
        self.assertNotRegex(ost[0], r"\d\.\d\d")

    def test_stopa_spoza_1_pp_odrzucona_bez_liczb_w_ostrzezeniu(self):
        stan = stan_ze_stopa("DE", 2.5, "2026-12-16", "ebc_stopa")
        self.przebieg(EBC, "2026-12-17T13:10:00Z", stan, SiecFix())
        po = self.przebieg(EBC, "2026-12-17T13:17:00Z", stan, siec_ebc(EBC_BEZ.replace("2.50%", "4.50%").replace("2.65%", "4.65%").replace("2.90%", "4.90%")))
        self.assertNotIn("wyn", po.zdarzenie("ebc"))
        ost = [u for u in po.uwagi if "komunikat banku odrzucony (stopa poza zakresem)" in u]
        self.assertEqual(len(ost), 1)
        self.assertNotRegex(ost[0], r"\d\.\d")

    def test_zrodlo_niedostepne_fallback_i_wstrzymanie_po_403(self):
        stan = stan_ze_stopa("DE", 2.5, "2026-12-16", "ebc_stopa")
        self.przebieg(EBC, "2026-12-17T13:10:00Z", stan, SiecFix())
        odmowa = BladZrodla("HTTP 403: https://www.ecb.europa.eu/rss/press.xml", wstrzymaj_h=6)
        siec = SiecFix(("rss/press.xml", odmowa))
        # Zrodlo stop ma juz nowa stopa: WYN z dotychczasowego mechanizmu, komunikat tylko wstrzymany.
        stan_ze_stopa("DE", 2.25, "2026-12-17", "ebc_stopa", stan=stan)
        pierwszy = self.przebieg(EBC, "2026-12-17T13:17:00Z", stan, siec)
        self.assertEqual(pierwszy.zdarzenie("ebc")["wyn"], "2.25")
        self.assertEqual(len(siec.zapytania), 1)
        self.assertIn("komunikat_ebc", stan.dane["wstrzymane"])
        self.assertTrue(any("HTTP 403" in u for u in pierwszy.uwagi))
        # Kolejne przebiegi w czasie wstrzymania nie pytaja ponownie.
        drugi = self.przebieg(EBC, "2026-12-17T13:22:00Z", stan, siec)
        self.assertEqual(len(siec.zapytania), 1)
        self.assertEqual(drugi.zdarzenie("ebc")["wyn"], "2.25")

    def test_zrodlo_niedostepne_bez_stop_brak_wyn(self):
        stan = stan_ze_stopa("DE", 2.5, "2026-12-16", "ebc_stopa")
        self.przebieg(EBC, "2026-12-17T13:10:00Z", stan, SiecFix())
        po = self.przebieg(EBC, "2026-12-17T13:17:00Z", stan, SiecFix(("rss/press.xml", BladZrodla("Timeout"))))
        self.assertEqual(po.zdarzenie("ebc")["pop"], "2.50")
        self.assertNotIn("wyn", po.zdarzenie("ebc"))

    def test_przyjety_wyn_zostaje_bez_ponownego_pytania(self):
        stan = stan_ze_stopa("DE", 2.5, "2026-12-16", "ebc_stopa")
        self.przebieg(EBC, "2026-12-17T13:10:00Z", stan, SiecFix())
        self.przebieg(EBC, "2026-12-17T13:17:00Z", stan, siec_ebc(EBC_PODWYZKA))
        siec = SiecFix()  # kazde zapytanie byloby bledem trasy
        pozniej = self.przebieg(EBC, "2026-12-17T20:00:00Z", stan, siec)
        self.assertEqual(pozniej.zdarzenie("ebc")["wyn"], "2.75")
        self.assertEqual(siec.zapytania, [])
        # Stopy dochodza do tej samej wartosci pozniej (odczyt z 23.12): cisza.
        stan_ze_stopa("DE", 2.75, "2026-12-23", "ebc_stopa", stan=stan)
        zgodne = self.przebieg(EBC, "2026-12-23T09:00:00Z", stan, SiecFix())
        self.assertEqual(zgodne.zdarzenie("ebc")["wyn"], "2.75")
        self.assertEqual(zgodne.uwagi, [])

    def test_stopa_ze_stop_rozna_od_komunikatu_daje_ostrzezenie_bez_liczb(self):
        stan = stan_ze_stopa("DE", 2.5, "2026-12-16", "ebc_stopa")
        self.przebieg(EBC, "2026-12-17T13:10:00Z", stan, SiecFix())
        stan_ze_stopa("DE", 2.25, "2026-12-17", "ebc_stopa", stan=stan)  # stopy mowia: obnizka
        po = self.przebieg(EBC, "2026-12-17T13:17:00Z", stan, siec_ebc(EBC_PODWYZKA))  # komunikat: podwyzka
        self.assertEqual(po.zdarzenie("ebc")["wyn"], "2.75")  # komunikat wygrywa
        ost = [u for u in po.uwagi if "rozni sie od komunikatu banku" in u]
        self.assertEqual(len(ost), 1)
        self.assertNotRegex(ost[0], r"\d\.\d")

    def test_po_12_godzinach_bez_komunikatu_nie_pytamy_wiecej(self):
        stan = stan_ze_stopa("DE", 2.5, "2026-12-16", "ebc_stopa")
        self.przebieg(EBC, "2026-12-17T13:10:00Z", stan, SiecFix())
        siec = SiecFix()
        self.przebieg(EBC, "2026-12-18T01:16:00Z", stan, siec)
        self.assertEqual(siec.zapytania, [])

    def test_boj_i_rpp_bez_komunikatu_zostaja_przy_stopach(self):
        boj = poz("boj", "2026-12-18", "15:30", "Asia/Tokyo", kraj="JP", etykieta="BOJ", rodzaj="bank", wartosc="stopy:JP:bank:st:0")
        rpp = poz("rpp", "2026-12-02", "14:00", "Europe/Warsaw", kraj="PL", etykieta="RPP", rodzaj="bank", wartosc="stopy:PL:bank:st:1")
        for pozycja, kod, teraz in ((boj, "JP", "2026-12-18T07:00:00Z"), (rpp, "PL", "2026-12-02T13:10:00Z")):
            stan = stan_ze_stopa(kod, 0.75, "2026-12-17", "bis")
            siec = SiecFix()
            p = self.przebieg(pozycja, teraz, stan, siec)
            self.assertEqual(siec.zapytania, [])
            self.assertEqual(p.uwagi, [])


class DziennikDecyzji(unittest.TestCase):
    """Dziennik w stan["kalendarz"]["dziennik"]: minuty decyzji, pojawienia sie w RSS, przyjecia WYN i odpowiedzi zrodla."""

    def przebieg(self, teraz, stan, siec, pozycja=EBC):
        return Przebieg(self, [pozycja], siec, teraz, stan=stan, klucz="")

    def stan_przed(self):
        stan = stan_ze_stopa("DE", 2.5, "2026-12-16", "ebc_stopa")
        self.przebieg("2026-12-17T13:10:00Z", stan, SiecFix())
        return stan

    def test_minuty_rss_i_wyn_oraz_linia_decyzji_po_przyjeciu(self):
        stan = self.stan_przed()
        self.assertEqual(stan.dane["kalendarz"].get("dziennik", {}), {})  # przed decyzja nic nie zapisujemy
        po = self.przebieg("2026-12-17T13:17:00Z", stan, siec_ebc())
        wpis = stan.dane["kalendarz"]["dziennik"]["ebc"]
        self.assertEqual((wpis["decyzja"], wpis["rss"], wpis["wyn"], wpis["wyn_zrodlo"]),
                         ("2026-12-17T13:15:00Z", "2026-12-17T13:17:00Z", "2026-12-17T13:17:00Z", "komunikat"))
        self.assertEqual(wpis["proby"], {"ok": 1, "blokada": 0, "blad": 0})
        self.assertEqual(auto.linie_decyzji(stan.dane, po.teraz),
                         ["DECYZJA ebc: decyzja 13:15Z, RSS 13:17Z (+2 min), WYN 13:17Z (+2 min), zrodlo OK"])
        self.assertEqual(po.uwagi, [])
        # Dziennik zawiera same minuty i liczniki: zadnej stopy.
        self.assertNotRegex(str(wpis), r"\d\.\d")
        # Kolejny przebieg nie zmienia zapisu i nie powtarza linii.
        pozniej = self.przebieg("2026-12-17T13:22:00Z", stan, SiecFix())
        self.assertEqual(stan.dane["kalendarz"]["dziennik"]["ebc"], wpis)
        self.assertEqual(auto.linie_decyzji(stan.dane, pozniej.teraz), [])

    def test_rss_pojawia_sie_pozniej_niz_decyzja(self):
        stan = self.stan_przed()
        stary = lambda: SiecFix(("rss/press.xml", ebc_kanal(czas="Wed, 16 Dec 2026 14:15:00 +0100",
                                                           adres="https://www.ecb.europa.eu//press/pr/date/2026/html/ecb.mp261216~1a2b3c4d5e.en.html")),
                                ("ecb.mp261216~1a2b3c4d5e", ebc_strona("16 December 2026", EBC_BEZ)))
        self.przebieg("2026-12-17T13:17:00Z", stan, stary())
        wpis = stan.dane["kalendarz"]["dziennik"]["ebc"]
        self.assertNotIn("rss", wpis)  # w kanale jeszcze komunikat z poprzedniego dnia
        self.assertNotIn("wyn", wpis)
        po = self.przebieg("2026-12-17T13:30:00Z", stan, siec_ebc())
        self.assertEqual((wpis["rss"], wpis["wyn"]), ("2026-12-17T13:30:00Z", "2026-12-17T13:30:00Z"))
        self.assertEqual(wpis["proby"], {"ok": 2, "blokada": 0, "blad": 0})
        self.assertEqual(auto.linie_decyzji(stan.dane, po.teraz),
                         ["DECYZJA ebc: decyzja 13:15Z, RSS 13:30Z (+15 min), WYN 13:30Z (+15 min), zrodlo OK"])

    def test_blokada_403_i_brak_wyn_po_30_minutach_jako_ostrzezenie(self):
        stan = self.stan_przed()
        siec = SiecFix(("rss/press.xml", BladZrodla("HTTP 403: https://www.ecb.europa.eu/rss/press.xml", wstrzymaj_h=6)))
        pierwszy = self.przebieg("2026-12-17T13:17:00Z", stan, siec)
        wpis = stan.dane["kalendarz"]["dziennik"]["ebc"]
        self.assertEqual(wpis["proby"], {"ok": 0, "blokada": 1, "blad": 0})
        self.assertFalse([u for u in pierwszy.uwagi if "BRAK WYN" in u])  # to dopiero 2 minuty po decyzji
        self.assertFalse([u for u in self.przebieg("2026-12-17T13:44:00Z", stan, siec).uwagi if "BRAK WYN" in u])  # 29 minut
        pozno = self.przebieg("2026-12-17T13:46:00Z", stan, siec)
        ost = [u for u in pozno.uwagi if "BRAK WYN po 30 min" in u]
        self.assertEqual(len(ost), 1)
        self.assertEqual(ost[0], "kalendarz: BRAK WYN po 30 min: ebc: decyzja 13:15Z, RSS brak, WYN brak, zrodlo BLOKADA")
        self.assertEqual(auto.linie_decyzji(stan.dane, pozno.teraz), [])
        # Po 12 godzinach nie ostrzegamy (okno odswiezania zamkniete).
        self.assertFalse([u for u in self.przebieg("2026-12-18T01:30:00Z", stan, SiecFix()).uwagi if "BRAK WYN" in u])

    def test_wyn_ze_stop_gdy_komunikatu_nie_ma_zapisuje_zrodlo_stopy(self):
        stan = self.stan_przed()
        stan_ze_stopa("DE", 2.25, "2026-12-17", "ebc_stopa", stan=stan)
        po = self.przebieg("2026-12-17T13:17:00Z", stan, SiecFix(("rss/press.xml", BladZrodla("ReadTimeout: https://x", wstrzymaj_h=1))))
        wpis = stan.dane["kalendarz"]["dziennik"]["ebc"]
        self.assertEqual((wpis["wyn_zrodlo"], wpis["proby"]["blokada"]), ("stopy", 1))
        self.assertEqual(auto.linie_decyzji(stan.dane, po.teraz),
                         ["DECYZJA ebc: decyzja 13:15Z, RSS brak, WYN 13:17Z (+2 min), zrodlo BLOKADA"])

    def test_klasy_pobrania(self):
        k = auto.klasa_pobrania
        self.assertEqual([k(x) for x in (None, "z pamięci (0.0 h)", "pobrane")], [None, None, "ok"])
        self.assertEqual([k(x) for x in ("BŁĄD: HTTP 403: https://x", "BŁĄD: HTTP 429: x", "BŁĄD: ReadTimeout: x", "BŁĄD: Timeout",
                                         "BŁĄD: wstrzymane do 2026-12-17T20:00:00Z po odmowie", "BŁĄD, użyta odpowiedź sprzed 0.1 h: HTTP 403: x")],
                         ["blokada"] * 6)
        self.assertEqual([k(x) for x in ("BŁĄD: HTTP 503: x", "BŁĄD: ConnectionError: x")], ["blad", "blad"])
        self.assertEqual(k("BŁĄD: w kanale brak komunikatu o decyzji"), "ok")  # serwer odpowiedzial, parser nie znalazl komunikatu

    def test_stare_wpisy_dziennika_sa_usuwane_po_60_dniach(self):
        stan = self.stan_przed()
        stan.dane["kalendarz"].setdefault("dziennik", {})["stary"] = {"decyzja": "2026-10-01T13:15:00Z", "proby": {}}
        self.przebieg("2026-12-17T13:17:00Z", stan, siec_ebc())
        self.assertNotIn("stary", stan.dane["kalendarz"]["dziennik"])


class Okna(unittest.TestCase):
    def test_cykl_co_5_minut_od_5_minut_przed_do_30_po_dla_bankow_z_godzina(self):
        p = Przebieg(self, [EBC], SiecFix(), "2026-12-17T13:00:00Z", stan=Stan(), klucz="")
        punkty = okna_otwarcia.cykl_bankow(t("2026-12-17T13:50:00Z"), p.plik)
        self.assertEqual([(r, a.strftime("%H:%M")) for r, a, rodzaj in punkty],
                         [("BANK ebc", m) for m in ("13:10", "13:15", "13:20", "13:25", "13:30", "13:35", "13:40", "13:45")])
        self.assertTrue(all(rodzaj == "kalendarz" for _, _, rodzaj in punkty))

    def test_kazde_budzenie_w_oknie_wymusza_budowanie_a_poza_oknem_nie(self):
        p = Przebieg(self, [EBC], SiecFix(), "2026-12-17T13:00:00Z", stan=Stan(), klucz="")
        teraz = t("2026-12-17T13:21:00Z")
        # Punkt +5 min (13:20) minal po ostatnim zbudowaniu 13:18: budowanie z rodzajem kalendarz.
        punkty = okna_otwarcia.cykl_bankow(teraz, p.plik)
        self.assertIn(("BANK ebc", t("2026-12-17T13:20:00Z"), "kalendarz"), punkty)
        # Przed oknem (13:05) i dlugo po (15:00) brak punktow.
        self.assertEqual(okna_otwarcia.cykl_bankow(t("2026-12-17T13:05:00Z"), p.plik), [])
        self.assertEqual(okna_otwarcia.cykl_bankow(t("2026-12-17T15:00:00Z"), p.plik), [])

    def test_dane_nie_banki_nie_dostaja_cyklu(self):
        nfp = poz("nfp", "2026-12-04", "08:30", "America/New_York", wartosc="fred:PAYEMS:roznica:K")
        p = Przebieg(self, [nfp], SiecFix(), "2026-12-04T12:00:00Z", stan=Stan(), klucz="")
        self.assertEqual(okna_otwarcia.cykl_bankow(t("2026-12-04T13:40:00Z"), p.plik), [])


if __name__ == "__main__":
    unittest.main()
