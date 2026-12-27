import * as THREE from "./vendor/three.module.js";
import { OrbitControls } from "./vendor/OrbitControls.js";

const $ = (id) => document.getElementById(id);
const stage = $("stage"),
  scene = new THREE.Scene();
const camera = new THREE.PerspectiveCamera(38, 1, 0.01, 1000);
camera.up.set(0, 0, 1);
camera.position.set(4, -6, 3);
const renderer = new THREE.WebGLRenderer({
  antialias: true,
  alpha: true,
  powerPreference: "high-performance",
});
renderer.outputColorSpace = THREE.SRGBColorSpace;
renderer.setPixelRatio(Math.min(devicePixelRatio, 2));
stage.append(renderer.domElement);
const controls = new OrbitControls(camera, renderer.domElement);
controls.enableDamping = true;
controls.target.set(0, 0, 1);
scene.add(new THREE.HemisphereLight(0xcfe0ff, 0x20242c, 2.2));
const key = new THREE.DirectionalLight(0xffffff, 2.8);
key.position.set(3, -4, 6);
scene.add(key);
const rim = new THREE.DirectionalLight(0xe63b45, 2);
rim.position.set(-4, 3, 3);
scene.add(rim);
const grid = new THREE.GridHelper(8, 16, 0x343c4b, 0x1c222d);
grid.rotation.x = Math.PI / 2;
scene.add(grid);
let library,
  modelGroup,
  mixerState = {
    playing: false,
    frame: 0,
    last: performance.now(),
    clip: null,
    bones: [],
    base: [],
    basePositions: [],
    helper: null,
    skinMeshes: [],
    inverseBind: [],
    parents: [],
  };

async function api(url) {
  const response = await fetch(url);
  const value = await response.json();
  if (!response.ok || value.error)
    throw Error(value.error || response.statusText);
  return value;
}
function toast(message) {
  $("toast").textContent = message;
  $("toast").style.display = "block";
  setTimeout(() => ($("toast").style.display = "none"), 5000);
}
function resize() {
  const w = stage.clientWidth,
    h = stage.clientHeight;
  renderer.setSize(w, h, false);
  camera.aspect = w / h;
  camera.updateProjectionMatrix();
}
window.addEventListener("resize", resize);

function clearModel() {
  if (!modelGroup) return;
  scene.remove(modelGroup);
  modelGroup.traverse((x) => {
    x.geometry?.dispose();
    x.material?.dispose();
  });
  modelGroup = null;
}
function hashColor(text) {
  let h = 0;
  for (const c of text) h = (h * 31 + c.charCodeAt(0)) | 0;
  return new THREE.Color().setHSL(((h >>> 0) % 360) / 360, 0.35, 0.46);
}
function buildModel(data) {
  clearModel();
  modelGroup = new THREE.Group();
  const pendingSkin = [];
  const bones = data.bones.map((b) => {
    const bone = new THREE.Bone();
    bone.name = b.name;
    bone.position.fromArray(b.position);
    return bone;
  });
  data.bones.forEach((b, i) =>
    (b.parent >= 0 && bones[b.parent] ? bones[b.parent] : modelGroup).add(
      bones[i],
    ),
  );
  for (const source of data.meshes) {
    if (!source.indices.length) continue;
    const geometry = new THREE.BufferGeometry();
    geometry.setAttribute(
      "position",
      new THREE.Float32BufferAttribute(source.positions, 3),
    );
    geometry.setIndex(source.indices);
    geometry.computeVertexNormals();
    const mesh = new THREE.Mesh(
      geometry,
      new THREE.MeshBasicMaterial({
        color: hashColor(source.material),
        side: THREE.DoubleSide,
      }),
    );
    if (source.skinIndices.length)
      pendingSkin.push({
        mesh,
        original: new Float32Array(source.positions),
        indices: source.skinIndices,
        weights: source.skinWeights,
      });
    mesh.name = source.name;
    modelGroup.add(mesh);
    const wire = new THREE.Mesh(
      geometry,
      new THREE.MeshBasicMaterial({
        color: 0xdce6f5,
        wireframe: true,
        transparent: true,
        opacity: 0.08,
        depthTest: false,
      }),
    );
    wire.renderOrder = 2;
    wire.visible = false;
    mesh.add(wire);
  }
  scene.add(modelGroup);
  const bindWorld = (data.bindMatrices || []).map((stored) =>
    stored ? new THREE.Matrix4().fromArray(stored) : null,
  );
  const bindPosition = new THREE.Vector3(),
    bindScale = new THREE.Vector3();
  bones.forEach((bone, index) => {
    if (!bindWorld[index]) return;
    const parent = data.bones[index].parent;
    const local = bindWorld[index].clone();
    if (parent >= 0 && bindWorld[parent]) {
      local.premultiply(bindWorld[parent].clone().invert());
    }
    local.decompose(bindPosition, bone.quaternion, bindScale);
  });
  modelGroup.updateMatrixWorld(true);
  const helper = new THREE.SkeletonHelper(modelGroup);
  helper.material.vertexColors = false;
  helper.material.color.set(0xff4050);
  helper.material.transparent = true;
  helper.material.opacity = 0.9;
  helper.material.depthTest = false;
  helper.renderOrder = 3;
  helper.visible = false;
  modelGroup.add(helper);
  mixerState.bones = bones;
  mixerState.base = bones.map((b) => b.quaternion.clone());
  mixerState.basePositions = bones.map((b) => b.position.clone());
  mixerState.helper = helper;
  mixerState.skinMeshes = pendingSkin;
  mixerState.parents = data.bones.map((b) => b.parent);
  mixerState.inverseBind = bones.map((b, i) => {
    const stored = data.bindMatrices?.[i];
    return stored
      ? new THREE.Matrix4().fromArray(stored).invert()
      : b.matrixWorld.clone().invert();
  });
  const center = new THREE.Vector3(0, 0, 1),
    size = 3;
  controls.target.copy(center);
  camera.position.set(0, -4.8, 1);
  camera.near = 0.01;
  camera.far = 100;
  camera.lookAt(center);
  camera.updateMatrixWorld(true);
  camera.updateProjectionMatrix();
  controls.update();
  controls.saveState();
  renderer.render(scene, camera);
  $("stats").textContent =
    `${data.meshes.length} mesh parts · ${data.bones.length} bones · ${renderer.info.render.triangles} triangles`;
}
function renderModels(filter = "") {
  const root = $("models");
  root.innerHTML = "";
  library.models
    .filter((x) => x.name.toLowerCase().includes(filter.toLowerCase()))
    .forEach((x) => {
      const b = document.createElement("button");
      b.className = "model";
      b.dataset.id = x.id;
      b.innerHTML = `<span class="avatar">${x.name.slice(0, 2).toUpperCase()}</span><span>${x.name}<small>${x.animations.length} animations</small></span>`;
      b.onclick = () => loadModel(x, b);
      root.append(b);
    });
}
function renderClips(item) {
  const root = $("clips");
  root.innerHTML = "";
  $("animHint").textContent = item.animations.length
    ? "Click an animation name to play it."
    : "No named animation clips were linked to this archive.";
  item.animations.forEach((clip) => {
    const b = document.createElement("button");
    b.className = "clip";
    b.innerHTML = `<i class="dot"></i><span title="${clip.name}">${clip.name}</span><small>${clip.frames}f</small>`;
    b.onclick = () => loadClip(clip, b);
    root.append(b);
  });
}
async function loadModel(item, button) {
  $("loading").classList.add("show");
  try {
    const data = await api(`/api/model?id=${encodeURIComponent(item.id)}`);
    buildModel(data);
    document
      .querySelectorAll(".model")
      .forEach((x) => x.classList.remove("active"));
    button.classList.add("active");
    $("title").textContent = item.name;
    renderClips(item);
    mixerState.clip = null;
    mixerState.playing = false;
    $("play").disabled = true;
    $("play").textContent = "▶";
  } catch (e) {
    toast(e.message);
  } finally {
    $("loading").classList.remove("show");
  }
}
async function loadClip(item, button) {
  $("loading").classList.add("show");
  try {
    const clip = await api(`/api/animation?id=${encodeURIComponent(item.id)}`);
    mixerState.clip = clip;
    mixerState.frame = 0;
    for (let i = 0; i < mixerState.bones.length; i++) {
      mixerState.bones[i].quaternion.copy(mixerState.base[i]);
      mixerState.bones[i].position.copy(mixerState.basePositions[i]);
    }
    applyClipRotations(mixerState, 0);
    mixerState.playing = true;
    document
      .querySelectorAll(".clip")
      .forEach((x) => x.classList.remove("active"));
    button.classList.add("active");
    $("play").disabled = false;
    $("play").textContent = "Ⅱ";
    $("animHint").textContent =
      `Playing ${clip.name} · ${clip.frames} frames at ${clip.fps} FPS`;
  } catch (e) {
    toast(e.message);
  } finally {
    $("loading").classList.remove("show");
  }
}
function applyClipRotations(state, frame) {
  for (let track = 0; track < state.clip.tracks.length; track++) {
    // Clip payloads use the numeric bone order. The game samples these
    // quaternions directly into the local joint transforms; they are not
    // frame-zero deltas and do not use the rig traversal array.
    const boneIndex = track;
    if (state.bones[boneIndex]) {
      const current = new THREE.Quaternion().fromArray(
        state.clip.tracks[track]?.[frame] || [0, 0, 0, 1],
      );
      state.bones[boneIndex].quaternion.copy(current).normalize();
      const positions = state.clip.positionTracks?.[track];
      if (positions?.[frame] && positions[0]) {
        state.bones[boneIndex].position
          .copy(state.basePositions[boneIndex])
          .add(
            new THREE.Vector3()
              .fromArray(positions[frame])
              .sub(new THREE.Vector3().fromArray(positions[0])),
          );
      }
    }
  }
}
function updateAnimation(now) {
  const s = mixerState;
  if (!s.playing || !s.clip) return;
  const speed = parseFloat($("speed").value) || 1;
  s.frame += ((now - s.last) / 1000) * s.clip.fps * speed;
  if (s.frame >= s.clip.frames) {
    if ($("loop").checked) s.frame %= s.clip.frames;
    else {
      s.frame = s.clip.frames - 1;
      s.playing = false;
      $("play").textContent = "▶";
    }
  }
  const frame = Math.floor(s.frame);
  for (let i = 0; i < s.bones.length; i++) {
    s.bones[i].quaternion.copy(s.base[i]);
    s.bones[i].position.copy(s.basePositions[i]);
  }
  applyClipRotations(s, frame);
  modelGroup.updateMatrixWorld(true);
  const matrices = s.bones.map((bone, i) =>
    bone.matrixWorld.clone().multiply(s.inverseBind[i]),
  );
  for (const skin of s.skinMeshes) {
    const out = skin.mesh.geometry.attributes.position.array,
      src = skin.original;
    for (let v = 0; v < src.length / 3; v++) {
      const x = src[v * 3],
        y = src[v * 3 + 1],
        z = src[v * 3 + 2];
      let ox = 0,
        oy = 0,
        oz = 0,
        total = 0;
      for (let j = 0; j < 4; j++) {
        const w = skin.weights[v * 4 + j] || 0;
        if (w <= 0) continue;
        const m = matrices[skin.indices[v * 4 + j]]?.elements;
        if (!m) continue;
        ox += (m[0] * x + m[4] * y + m[8] * z + m[12]) * w;
        oy += (m[1] * x + m[5] * y + m[9] * z + m[13]) * w;
        oz += (m[2] * x + m[6] * y + m[10] * z + m[14]) * w;
        total += w;
      }
      if (total) {
        out[v * 3] = ox / total;
        out[v * 3 + 1] = oy / total;
        out[v * 3 + 2] = oz / total;
      }
    }
    skin.mesh.geometry.attributes.position.needsUpdate = true;
  }
  if (s.helper) s.helper.visible = false;
}
function animate(now) {
  requestAnimationFrame(animate);
  mixerState.last ??= now;
  updateAnimation(now);
  mixerState.last = now;
  controls.update();
  renderer.render(scene, camera);
}
$("search").oninput = (e) => renderModels(e.target.value);
$("reset").onclick = () => {
  controls.reset();
};
$("play").onclick = () => {
  mixerState.playing = !mixerState.playing;
  $("play").textContent = mixerState.playing ? "Ⅱ" : "▶";
};
async function start() {
  try {
    library = await api("/api/library");
    $("gamePath").textContent = library.game;
    renderModels();
  } catch (e) {
    toast(e.message);
  }
  resize();
  requestAnimationFrame(animate);
}
start();
