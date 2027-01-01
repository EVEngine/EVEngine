import importlib.util
import io
from pathlib import Path
import unittest
from unittest.mock import MagicMock, Mock, patch

spec = importlib.util.spec_from_file_location('scene_search', Path(__file__).parents[1] / 'scene_search.py')
scene = importlib.util.module_from_spec(spec)
spec.loader.exec_module(scene)


class ClientTests(unittest.TestCase):
    def test_failed_initialize_closes_both_resources(self):
        sock = MagicMock()
        sock.__enter__.return_value = sock
        stream = io.StringIO('{"id":1,"error":{"message":"rejected"}}\n')
        sock.makefile.return_value = stream
        with patch.object(scene.socket, 'create_connection', return_value=sock):
            with self.assertRaises(RuntimeError):
                scene.Client(7547)
        self.assertTrue(stream.closed)
        sock.__exit__.assert_called_once()

    def test_transport_failure_does_not_rebuild(self):
        client = Mock()
        client.tool.side_effect = RuntimeError('disconnected')
        with patch.object(scene, 'build') as build:
            with self.assertRaises(RuntimeError):
                scene.ready(client, Mock(identity='model'), 'host')
            build.assert_not_called()

    def test_only_missing_or_stale_index_is_rebuilt(self):
        for code in ('not_found', 'conflict', 'scene-unavailable', 'internal_error'):
            with self.subTest(code=code):
                client = Mock()
                status = {'host': 'host', 'model': 'model'}
                client.tool.side_effect = [scene.ToolError({'error': code}), status]
                encoder = Mock(identity='model')
                with patch.object(scene, 'build') as build:
                    if code in ('not_found', 'conflict'):
                        self.assertEqual(scene.ready(client, encoder, 'host'), status)
                        build.assert_called_once_with(client, encoder, 'host')
                    else:
                        with self.assertRaises(scene.ToolError):
                            scene.ready(client, encoder, 'host')
                        build.assert_not_called()

    def test_matching_index_is_reused(self):
        client = Mock()
        status = {'host': 'host', 'model': 'model'}
        client.tool.return_value = status
        with patch.object(scene, 'build') as build:
            self.assertEqual(scene.ready(client, Mock(identity='model'), 'host'), status)
            build.assert_not_called()
