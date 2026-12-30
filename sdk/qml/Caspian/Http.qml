// Caspian HTTP service. Works only with the "network" permission.
//
//   Http.getJson("https://example.com/api/items", (data, error) => {
//       if (error) return console.log(error.message)
//       list.model = data
//   })
//   Http.postJson(url, { name: "Ali" }, (data, error) => { ... })
//
// error is null on success, otherwise { code, status, message }:
//   code "offline"  - no answer (no network, DNS failure or timeout)
//   code "http"     - the server answered with an error status
//   code "parse"    - the answer was not valid JSON
pragma Singleton
import QtQuick

QtObject {
    property int timeout: 15000     // milliseconds
    property int retries: 1         // retried only when the server did not answer

    function request(method, url, body, headers, callback, attempt) {
        const xhr = new XMLHttpRequest()
        xhr.open(method, url)
        xhr.timeout = timeout
        if (body !== undefined && body !== null)
            xhr.setRequestHeader("Content-Type", "application/json")
        const extra = headers || {}
        for (const key in extra)
            xhr.setRequestHeader(key, extra[key])
        xhr.onreadystatechange = () => {
            if (xhr.readyState !== XMLHttpRequest.DONE)
                return
            if (xhr.status === 0) {
                if ((attempt || 0) < retries)
                    return request(method, url, body, headers, callback, (attempt || 0) + 1)
                return callback(null, { code: "offline", status: 0,
                                        message: "No internet connection" })
            }
            if (xhr.status < 200 || xhr.status >= 300)
                return callback(null, { code: "http", status: xhr.status,
                                        message: "Server error: " + xhr.status })
            let data = xhr.responseText
            if (data.length === 0)
                return callback(null, null)
            try {
                data = JSON.parse(data)
            } catch (e) {
                return callback(null, { code: "parse", status: xhr.status,
                                        message: "The server response cannot be read" })
            }
            callback(data, null)
        }
        xhr.send(body === undefined || body === null ? null : JSON.stringify(body))
    }
    function getJson(url, callback, headers) {
        request("GET", url, null, headers, callback, 0)
    }
    function postJson(url, body, callback, headers) {
        request("POST", url, body, headers, callback, 0)
    }
}
