// Assets/Editor, built-in pipeline, linear project, com.unity.nuget.newtonsoft-json
using System;
using System.IO;
using System.Linq;
using Newtonsoft.Json.Linq;
using UnityEngine;
using UnityEngine.Rendering;
using Object = UnityEngine.Object;

public static class CornellCapture {
    static Vector3 Position(JToken v) => new Vector3((float)v[0], (float)v[1], -(float)v[2]);

    public static void Run() {
        string path = Environment.GetEnvironmentVariable("CORNELL_SCENE");
        var    data = JObject.Parse(File.ReadAllText(path));
        if ((string)data["protocol"] != "cornell-v1" || GraphicsSettings.currentRenderPipeline != null ||
            QualitySettings.activeColorSpace != ColorSpace.Linear)
            throw new InvalidOperationException("Expected cornell-v1, linear built-in pipeline");
        int size          = (int)data["size"];
        var mesh          = new Mesh { vertices = data["vertices"].Select(Position).ToArray() };
        var groups        = data["groups"].ToArray();
        mesh.subMeshCount = groups.Length;
        for (int i = 0; i < groups.Length; i++) {
            var t = groups[i]["indices"].Values<int>().ToArray();
            mesh.SetTriangles(t.Concat(t.Reverse()).ToArray(), i);
        }
        var camera   = new GameObject("Cornell").AddComponent<Camera>();
        var target   = new RenderTexture(size, size, 24, RenderTextureFormat.ARGB32, RenderTextureReadWrite.sRGB);
        var read     = new Texture2D(size, size, TextureFormat.RGB24, false);
        var material = new Material(Shader.Find("Unlit/Color"));
        var previous = RenderTexture.active;
        try {
            camera.enabled         = false;
            camera.targetTexture   = target;
            camera.cullingMask     = 0;
            camera.clearFlags      = CameraClearFlags.SolidColor;
            camera.backgroundColor = Color.black;
            camera.fieldOfView     = (float)data["fov"];
            camera.aspect          = 1;
            camera.allowHDR = camera.allowMSAA = false;
            camera.transform.position          = Position(data["eye"]);
            foreach (bool ids in new[] { false, true }) {
                using (var cmd = new CommandBuffer()) {
                    for (int i = 0; i < groups.Length; i++) {
                        var   kd    = groups[i]["Kd"];
                        int   n     = i + 1;
                        Color id    = new Color32((byte)((n & 1) * 255), (byte)(((n >> 1) & 1) * 255),
                                                  (byte)((n >> 2) * 127), 255);
                        var   props = new MaterialPropertyBlock();
                        props.SetColor("_Color", ids ? id : new Color((float)kd[0], (float)kd[1], (float)kd[2]).gamma);
                        cmd.DrawMesh(mesh, Matrix4x4.identity, material, i, 0, props);
                    }
                    camera.AddCommandBuffer(CameraEvent.AfterEverything, cmd);
                    camera.Render();
                    camera.RemoveAllCommandBuffers();
                }
                RenderTexture.active = target;
                read.ReadPixels(new Rect(0, 0, size, size), 0, 0);
                read.Apply();
                File.WriteAllBytes(Path.Combine(Path.GetDirectoryName(path), ids ? "unity_ids.png" : "unity.png"),
                                   read.EncodeToPNG());
            }
        } finally {
            RenderTexture.active = previous;
            camera.targetTexture = null;
            foreach (Object o in new Object[] { camera.gameObject, mesh, material, target, read })
                Object.DestroyImmediate(o);
        }
    }
}
