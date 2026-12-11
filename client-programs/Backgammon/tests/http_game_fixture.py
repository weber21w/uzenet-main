"""Isolated shared HTTP service for transport and actual-ROM tests."""
import sys
from pathlib import Path
import threading
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'server'))
from backgammon_service import GameService, handler, ThreadingHTTPServer
from backgammon_adapter import BackgammonAdapter


class HTTPGame:
    def __init__(self, engine=None, clock=None):
        self.service=GameService(engine,**({'clock':clock} if clock else {}))
        self.http=ThreadingHTTPServer(('127.0.0.1',0),handler(self.service))
        self.port=self.http.server_port
        self.bridge=BackgammonAdapter(self.port,**({'clock':clock} if clock else {}))
        self.worker=threading.Thread(target=self.http.serve_forever,daemon=True)
        self.worker.start()
    def close(self):
        self.http.shutdown(); self.http.server_close(); self.worker.join(timeout=3)
