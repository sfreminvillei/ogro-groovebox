# ADR 0004: identidad OGRO y adaptación nativa de Duende

## Estado

Aceptado el 26 de septiembre de 2026.

## Decisión

El producto pasa a llamarse **OGRO — GrooveBox**. El ejecutable se llama `ogro` y el cliente JACK del hito actual, `ogro-m4`. El namespace C++ `groovebox` se conserva porque describe el dominio y no forma parte de la identidad pública.

El secuenciador de Duende Aerodinámico se adaptará como funcionalidad nativa sobre el reloj de audio de OGRO. No se incrustará la aplicación web ni un runtime de navegador. La importación del formato original, si se dispone de él, se realizará fuera del hilo de tiempo real mediante una frontera explícita de conversión y validación.

## Consecuencias

- Los comandos y paquetes nuevos usan el nombre OGRO.
- Los reportes históricos M0–M3 pueden conservar nombres antiguos como evidencia de las versiones probadas.
- M4 reserva memoria fija para 64 pasos y acepta internamente 16/32/64, aunque su interfaz expone 16.
- Las funciones avanzadas de Duende se planifican para M7 y la persistencia/importación exacta para M8.
