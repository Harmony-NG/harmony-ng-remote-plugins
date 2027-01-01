import unittest
from preview import Remote, DEMO


class BrowserTests(unittest.TestCase):
    def setUp(self):
        self.app = Remote(DEMO)
        self.addCleanup(self.app.close)
        self.view = self.app.view
        self.assertEqual(self.view()["title"], "Sonos")

    def test_browse(self):
        self.assertEqual(self.view("fav")["items"][0]["label"], "Morning radio")
        self.assertEqual(self.view("next")["items"][0]["label"], "Soul classics")
        self.view("prev")
        self.assertEqual(self.view("1")["items"][0]["text"], "Jazz café • Sonos")
        self.assertEqual(self.view("back")["title"], "Favourites")
        self.assertEqual(self.view("back")["title"], "Sonos")
        self.assertEqual(self.view("list")["title"], "Playlists")

    def test_search(self):
        self.view("find")
        rows = self.view("/5299")["items"]
        self.assertEqual([r["label"] for r in rows], ["Jazz café", "Sunday jazz"])
        self.assertEqual(self.view("back")["title"], "5299")
        self.assertEqual(self.view("/111")["items"][0]["text"], "No results")

    def test_tap_search(self):
        self.view("find")
        for key in ["a","5","a","2","b","9","b","9"]:
            self.view(key)
        self.assertEqual(len(self.view("go")["items"]),2)

    def test_retry(self):
        self.app.data = None
        self.assertEqual(self.view("list")["items"][1]["id"], "retry")
        self.app.data = DEMO
        self.assertEqual(self.view("retry")["items"][0]["label"], "Sunday jazz")

    def test_radio_budget(self):
        self.app.data = {"Playlists": ['"🎵' * 100] * 4}
        rows = self.view("list")["items"]
        self.assertEqual(len(rows), 4)
        self.assertTrue(all(r["label"].endswith("…") for r in rows))

    def test_now(self):
        def cached(req):
            self.assertEqual(req["args"]["action"], "now")
            return dict(id=req["id"],ok=True,result=dict(players=2,room="Studio",t0="playing",t1="Track"))
        self.app.data = cached
        self.assertEqual(self.view("now")["items"][1]["text"],"Track")
        self.assertEqual(self.view("refresh")["items"][0]["text"],"Studio: playing")

    def test_slow_playlist_does_not_offer_replay(self):
        calls = []
        def slow(req):
            args = req["args"]
            calls.append(args["action"])
            if args["action"] == "browse":
                return dict(id=req["id"], ok=True, result=dict(
                    players=2, room="Studio", token=42, mask=1, t0="Jazz"))
            self.assertEqual(args["params"], {"token": 42, "row": 0})
            return dict(id=req["id"], ok=False, code=400,
                        error="Still starting. Check queue before retry")
        self.app.data = slow
        self.view("list")
        self.assertIn("Studio", self.view("0")["items"][0]["text"])
        items = self.view("play")["items"]
        self.assertIn("Still starting", items[0]["text"])
        self.assertEqual(items[1]["id"], "reload")
        self.view("reload")
        self.assertEqual(calls, ["browse", "play", "browse"])
