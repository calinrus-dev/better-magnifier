# Better Magnifier para Windows

[English](QUICK-GUIDE.md)

Better Magnifier amplía el escritorio con la Lupa de Windows. Puedes usar el teclado, la rueda del ratón o un pellizco de tres dedos en un panel táctil de precisión.

## Instalar o actualizar

Con Windhawk instalado en Windows x64, descarga el paquete de Windows de la versión 4.0, extráelo y abre PowerShell como administrador en esa carpeta. La actualización conserva los ajustes de Windhawk. [Descargas](https://github.com/calinrus-dev/better-magnifier/releases/tag/v4.0.0)

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File scripts/install-local.ps1
```

## Controles

![Minimenú de Better Magnifier en Windows. Incluye los controles de zoom, ratón, panel táctil, lectura, borde y compatibilidad.](minimenu-es.png)

| Qué quieres hacer | Cómo hacerlo |
|---|---|
| Abrir el minimenú | **Win + Alt + M**. Si está ocupado, **Win + Ctrl + Alt + M**. |
| Acercar o alejar | **Win + más o menos**, también en el teclado numérico. Con la rueda, mantén **Win**. |
| Ampliar con el panel táctil | Separa o junta tres dedos. El zoom continuo del mod requiere la vista de pantalla completa. |
| Configurar el borde, el lector o los controles | Abre el minimenú. En **Compatibilidad** puedes consultar el estado del motor, del filtro de gestos y de la protección del puntero. |
| Cambiar de vista | **Ctrl + Alt + F** para pantalla completa, **Ctrl + Alt + L** para lente y **Ctrl + Alt + D** para acoplada. |
| Ajustar el seguimiento al escribir | **Win + Ctrl + M** abre los ajustes de la Lupa. En pantalla completa activa **Cursor de texto** y elige **Dentro de los bordes de la pantalla**. |
| Cerrar la Lupa | **Win + Esc**. |

**Si la vista se mueve mientras escribes**, la 4.0 protege durante la escritura el puntero quieto cuando están activos los controles de ratón y la protección nativa. El seguimiento del cursor de texto sigue a cargo de Windows. Para comparar con la Lupa de Windows en el mismo campo y al mismo aumento, abre **Compatibilidad → Usar solo los controles de Windows**. Vuelve a seleccionar la opción para reactivar los gestos del mod.

Si la vista salta al escribir, puedes medirla con la Lupa ampliada. Desde el paquete x64, ejecuta `build\native-performance.exe --observe-writing`, vuelve al campo de texto y escribe durante 20 segundos. El resultado contiene recuentos de movimiento. Puedes compartirlos junto con el nivel de zoom, la versión de Windows y el nombre del programa. [Guía de diagnóstico](REFERENCE.md#diagnostics) · [Comunicar un problema](https://github.com/calinrus-dev/better-magnifier/issues/new?template=bug-report.md)
