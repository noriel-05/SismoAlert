// SeismoAlert - Panel de administración
// Lee las lecturas y los eventos desde Firebase Realtime Database.

import { initializeApp } from "https://www.gstatic.com/firebasejs/10.14.1/firebase-app.js";
import {
  getAuth,
  signInWithEmailAndPassword,
  onAuthStateChanged
} from "https://www.gstatic.com/firebasejs/10.14.1/firebase-auth.js";
import {
  getDatabase,
  ref,
  query,
  orderByChild,
  limitToLast,
  onValue
} from "https://www.gstatic.com/firebasejs/10.14.1/firebase-database.js";
import { firebaseConfig, panelUsuario } from "./config.js";

// ---------------- Configuración ----------------
const UMBRAL = 0.40;                 // m/s², el mismo valor que usa el ESP32 (sketch_alertasismicaV1)
const SIN_DATOS_MS = 15000;          // pasado este tiempo sin lecturas se avisa
const MAX_EVENTOS = 30;              // eventos que se muestran en la tabla
const MAX_FILAS_LECTURAS = 20;       // filas de la tabla de historial

// ---------------- Firebase ----------------
const app = initializeApp(firebaseConfig);
const auth = getAuth(app);
const db = getDatabase(app);

// ---------------- Elementos de la página ----------------
const $ = (id) => document.getElementById(id);

const aviso = $("aviso");
const selCantidad = $("sel-cantidad");

const estadoBadge = $("estado-badge");
const estadoDetalle = $("estado-detalle");
const valorVariacion = $("valor-variacion");
const unidadVariacion = $("unidad-variacion");
const ejeX = $("eje-x");
const ejeY = $("eje-y");
const ejeZ = $("eje-z");
const ultimaFecha = $("ultima-fecha");
const conexion = $("conexion");
const tablaEventos = $("tabla-eventos");
const tablaLecturas = $("tabla-lecturas");

$("texto-umbral").textContent = UMBRAL.toFixed(2);

// ---------------- Estado interno ----------------
let detenerLecturas = null;
let detenerEventos = null;
let ultimaLectura = null;

// ---------------- Gráficas (Chart.js) ----------------
Chart.defaults.color = "#94a3b8";
Chart.defaults.borderColor = "rgba(148, 163, 184, 0.2)";

const graficaVariacion = new Chart($("grafica-variacion"), {
  type: "line",
  data: {
    labels: [],
    datasets: [
      {
        label: "Variación (m/s²)",
        data: [],
        borderColor: "#38bdf8",
        backgroundColor: "rgba(56, 189, 248, 0.15)",
        fill: true,
        tension: 0.25,
        pointRadius: 0
      },
      {
        label: "Umbral",
        data: [],
        borderColor: "#ef4444",
        borderDash: [6, 6],
        pointRadius: 0
      }
    ]
  },
  options: {
    responsive: true,
    maintainAspectRatio: false,
    animation: false,
    interaction: { mode: "index", intersect: false },
    scales: {
      y: { beginAtZero: true, title: { display: true, text: "m/s²" } },
      x: { ticks: { maxTicksLimit: 8 } }
    }
  }
});

const graficaEjes = new Chart($("grafica-ejes"), {
  type: "line",
  data: {
    labels: [],
    datasets: [
      { label: "Eje X", data: [], borderColor: "#f472b6", tension: 0.25, pointRadius: 0 },
      { label: "Eje Y", data: [], borderColor: "#a3e635", tension: 0.25, pointRadius: 0 },
      { label: "Eje Z", data: [], borderColor: "#fbbf24", tension: 0.25, pointRadius: 0 }
    ]
  },
  options: {
    responsive: true,
    maintainAspectRatio: false,
    animation: false,
    interaction: { mode: "index", intersect: false },
    scales: {
      y: { title: { display: true, text: "m/s²" } },
      x: { ticks: { maxTicksLimit: 8 } }
    }
  }
});

// ---------------- Funciones de apoyo ----------------

// El timestamp debe estar en milisegundos (13 dígitos).
// Si el ESP32 lo manda en segundos (10 dígitos), aquí se convierte a milisegundos.
function normalizarRegistro(registro) {
  if (typeof registro.timestamp === "number" && registro.timestamp < 100000000000) {
    registro.timestamp = registro.timestamp * 1000;
  }
  return registro;
}

function formatearFecha(ts) {
  return new Date(ts).toLocaleString("es-PA");
}

function formatearFechaLarga(ts) {
  // Ejemplo: "jueves, 12 de marzo de 2026, 5:43:10 p. m."
  return new Date(ts).toLocaleString("es-PA", {
    weekday: "long",
    day: "numeric",
    month: "long",
    year: "numeric",
    hour: "numeric",
    minute: "2-digit",
    second: "2-digit",
    hour12: true
  });
}

function formatearHora(ts) {
  return new Date(ts).toLocaleTimeString("es-PA");
}

function numero(valor, decimales = 2) {
  return typeof valor === "number" ? valor.toFixed(decimales) : "—";
}

function formatearEdad(ms) {
  const seg = Math.floor(ms / 1000);
  if (seg < 60) return seg + " s";
  const min = Math.floor(seg / 60);
  if (min < 60) return min + " min";
  const horas = Math.floor(min / 60);
  if (horas < 48) return horas + " h";
  return Math.floor(horas / 24) + " días";
}

function mostrarAviso(texto) {
  aviso.textContent = texto;
  aviso.classList.toggle("oculto", texto === "");
}

function traducirErrorLogin(codigo) {
  switch (codigo) {
    case "auth/invalid-credential":
    case "auth/wrong-password":
    case "auth/user-not-found":
      return "Correo o contraseña incorrectos.";
    case "auth/invalid-email":
      return "El correo no tiene un formato válido.";
    case "auth/too-many-requests":
      return "Demasiados intentos. Espera un momento e inténtalo de nuevo.";
    case "auth/network-request-failed":
      return "No hay conexión a internet.";
    default:
      return "No se pudo iniciar sesión (" + codigo + ").";
  }
}

function agregarFila(cuerpo, celdas, claseEstado) {
  const fila = document.createElement("tr");
  celdas.forEach((texto, i) => {
    const celda = document.createElement("td");
    celda.textContent = texto;
    if (claseEstado && i === celdas.length - 1) celda.className = claseEstado;
    fila.appendChild(celda);
  });
  cuerpo.appendChild(fila);
}

function filaVacia(cuerpo, columnas, texto) {
  const fila = document.createElement("tr");
  const celda = document.createElement("td");
  celda.colSpan = columnas;
  celda.className = "vacio";
  celda.textContent = texto;
  fila.appendChild(celda);
  cuerpo.appendChild(fila);
}

function claseEstado(estado) {
  return estado === "ALERTA" ? "est-alerta" : "est-normal";
}

// ---------------- Tarjetas de estado ----------------
function actualizarTarjetas() {
  if (!ultimaLectura) {
    estadoBadge.textContent = "—";
    estadoBadge.className = "badge";
    estadoDetalle.textContent = "Sin datos";
    valorVariacion.textContent = "—";
    ejeX.textContent = ejeY.textContent = ejeZ.textContent = "—";
    ultimaFecha.textContent = "—";
    conexion.textContent = "Sin datos";
    conexion.className = "conexion";
    return;
  }

  const l = ultimaLectura;
  estadoBadge.textContent = l.estado || "—";
  estadoBadge.className = "badge " + (l.estado === "ALERTA" ? "alerta" : "normal");
  estadoDetalle.textContent = "Dispositivo: " + (l.dispositivo || "—");
  valorVariacion.textContent = numero(l.valor);
  unidadVariacion.textContent = l.unidad || "m/s²";
  ejeX.textContent = numero(l.ejeX);
  ejeY.textContent = numero(l.ejeY);
  ejeZ.textContent = numero(l.ejeZ);
  ultimaFecha.textContent = formatearFechaLarga(l.timestamp);

  const edad = Date.now() - l.timestamp;
  if (edad <= SIN_DATOS_MS) {
    conexion.textContent = "Dispositivo en línea";
    conexion.className = "conexion en-linea";
  } else {
    conexion.textContent = "Sin datos recientes (hace " + formatearEdad(edad) + ")";
    conexion.className = "conexion sin-datos";
  }
}

setInterval(actualizarTarjetas, 5000);

// ---------------- Escuchar Firebase ----------------
function escucharLecturas() {
  if (detenerLecturas) detenerLecturas();

  const cantidad = Number(selCantidad.value);
  const consulta = query(ref(db, "lecturas"), orderByChild("timestamp"), limitToLast(cantidad));

  detenerLecturas = onValue(
    consulta,
    (snapshot) => {
      mostrarAviso("");

      const lecturas = [];
      snapshot.forEach((hijo) => {
        lecturas.push(normalizarRegistro(hijo.val()));
      });

      ultimaLectura = lecturas.length ? lecturas[lecturas.length - 1] : null;
      actualizarTarjetas();

      // Gráfica de variación
      graficaVariacion.data.labels = lecturas.map((l) => formatearHora(l.timestamp));
      graficaVariacion.data.datasets[0].data = lecturas.map((l) => l.valor);
      graficaVariacion.data.datasets[1].data = lecturas.map(() => UMBRAL);
      graficaVariacion.update();

      // Gráfica de ejes
      graficaEjes.data.labels = graficaVariacion.data.labels;
      graficaEjes.data.datasets[0].data = lecturas.map((l) => l.ejeX);
      graficaEjes.data.datasets[1].data = lecturas.map((l) => l.ejeY);
      graficaEjes.data.datasets[2].data = lecturas.map((l) => l.ejeZ);
      graficaEjes.update();

      // Tabla de historial (las más recientes primero)
      tablaLecturas.innerHTML = "";
      if (lecturas.length === 0) {
        filaVacia(tablaLecturas, 6, "Todavía no hay lecturas registradas.");
      } else {
        lecturas.slice(-MAX_FILAS_LECTURAS).reverse().forEach((l) => {
          agregarFila(
            tablaLecturas,
            [formatearFecha(l.timestamp), numero(l.valor), numero(l.ejeX), numero(l.ejeY), numero(l.ejeZ), l.estado || "—"],
            claseEstado(l.estado)
          );
        });
      }
    },
    (error) => {
      mostrarAviso("No se pudieron leer las lecturas: " + error.message);
    }
  );
}

function escucharEventos() {
  if (detenerEventos) detenerEventos();

  const consulta = query(ref(db, "eventos"), orderByChild("timestamp"), limitToLast(MAX_EVENTOS));

  detenerEventos = onValue(
    consulta,
    (snapshot) => {
      const eventos = [];
      snapshot.forEach((hijo) => {
        eventos.push(normalizarRegistro(hijo.val()));
      });

      tablaEventos.innerHTML = "";
      if (eventos.length === 0) {
        filaVacia(tablaEventos, 6, "No se han detectado eventos de vibración.");
        return;
      }
      eventos.reverse().forEach((e) => {
        agregarFila(
          tablaEventos,
          [formatearFecha(e.timestamp), e.dispositivo || "—", e.variable || "—", numero(e.valor), e.unidad || "—", e.estado || "—"],
          claseEstado(e.estado)
        );
      });
    },
    (error) => {
      mostrarAviso("No se pudieron leer los eventos: " + error.message);
    }
  );
}

function detenerEscucha() {
  if (detenerLecturas) detenerLecturas();
  if (detenerEventos) detenerEventos();
  detenerLecturas = null;
  detenerEventos = null;
  ultimaLectura = null;
}

// ---------------- Acceso a la base de datos ----------------
// El panel entra solo, con el usuario de lectura definido en config.js.
async function conectar() {
  if (!panelUsuario || !panelUsuario.email || !panelUsuario.password) {
    mostrarAviso("Falta configurar panelUsuario (correo y contraseña) en js/config.js.");
    return;
  }
  try {
    await signInWithEmailAndPassword(auth, panelUsuario.email, panelUsuario.password);
  } catch (error) {
    mostrarAviso("No se pudo conectar con la base de datos: " + traducirErrorLogin(error.code));
  }
}

selCantidad.addEventListener("change", () => {
  if (auth.currentUser) escucharLecturas();
});

onAuthStateChanged(auth, (usuario) => {
  if (usuario) {
    mostrarAviso("");
    escucharLecturas();
    escucharEventos();
  } else {
    detenerEscucha();
    actualizarTarjetas();
    conectar();
  }
});