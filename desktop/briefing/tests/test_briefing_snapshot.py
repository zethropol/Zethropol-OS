import datetime
import importlib.machinery
import importlib.util
import json
import tempfile
import unittest
from pathlib import Path


def _load_snapshot_module():
    script_path = Path(__file__).resolve().parent.parent / "bin" / "zethropol-briefing-snapshot"
    loader = importlib.machinery.SourceFileLoader("zethropol_briefing_snapshot", str(script_path))
    spec = importlib.util.spec_from_loader(loader.name, loader)
    mod = importlib.util.module_from_spec(spec)
    loader.exec_module(mod)
    return mod


class BriefingSnapshotTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.mod = _load_snapshot_module()

    def test_weather_birthdays_and_todo_summary(self):
        with tempfile.TemporaryDirectory() as tmp:
            home = Path(tmp)
            weather_path = home / ".cache" / "zethropol" / "weather" / "cache.json"
            weather_path.parent.mkdir(parents=True)
            weather_path.write_text(
                json.dumps({
                    "locationName": "Ümraniye",
                    "temperatureC": 12.4,
                    "condition": "Açık",
                    "dailyForecast": [{"dateIso": "2027-01-01", "tempMinC": 5, "tempMaxC": 15, "precipProbability": 20}],
                }),
                encoding="utf-8",
            )

            bday_path = home / ".config" / "plasmashell" / "zethropol_birthdays.json"
            bday_path.parent.mkdir(parents=True)
            bday_path.write_text(
                json.dumps({
                    "records": [
                        {"firstName": "Ali", "lastName": "Yılmaz", "month": 1, "day": 1},
                        {"firstName": "Ayşe", "lastName": "Demir", "month": 1, "day": 2},
                        {"firstName": "Can", "lastName": "Kaya", "month": 1, "day": 5},
                        {"firstName": "Uzak", "lastName": "Kişi", "month": 3, "day": 10},
                    ]
                }),
                encoding="utf-8",
            )

            todo_path = home / ".local" / "share" / "zethropol-todo" / "tasks.json"
            todo_path.parent.mkdir(parents=True)
            todo_path.write_text(
                json.dumps({
                    "tasks": [
                        {"title": "Fatura öde", "completed": False, "dueDate": "2027-01-01"},
                        {"title": "Tamamlandı", "completed": True, "dueDate": "2027-01-01"},
                    ]
                }),
                encoding="utf-8",
            )

            snap = self.mod.build_snapshot(home=home, today=datetime.date(2027, 1, 1), upcoming_days=7)
            self.assertEqual(snap["date"], "01.01.2027")
            self.assertTrue(len(snap["updatedAt"]) == 5)
            tags = {item["tag"]: item["text"] for item in snap["briefing"]}
            self.assertIn("HAVA", tags)
            self.assertIn("Ümraniye: 12°C", tags["HAVA"])
            self.assertIn("DOĞUM GÜNÜ", tags)
            self.assertIn("Ali Yılmaz", tags["DOĞUM GÜNÜ"])
            self.assertIn("YAKLAŞAN DOĞUM GÜNÜ", tags)
            self.assertIn("Ayşe Demir (Yarın)", tags["YAKLAŞAN DOĞUM GÜNÜ"])
            self.assertIn("Can Kaya (4 gün)", tags["YAKLAŞAN DOĞUM GÜNÜ"])
            self.assertNotIn("Uzak Kişi", tags["YAKLAŞAN DOĞUM GÜNÜ"])
            self.assertIn("GÖREV", tags)
            self.assertIn("Fatura öde", tags["GÖREV"])

    def test_section_filters(self):
        with tempfile.TemporaryDirectory() as tmp:
            home = Path(tmp)
            snap = self.mod.build_snapshot(
                home=home,
                today=datetime.date(2027, 1, 1),
                show_weather=False,
                show_birthdays=False,
                show_todo=False,
            )
            self.assertEqual(len(snap["briefing"]), 1)
            self.assertEqual(snap["briefing"][0]["tag"], "DURUM")


if __name__ == "__main__":
    unittest.main()
