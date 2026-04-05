function updateDashboard() {
    fetch("/status")
        .then(res => res.json())
        .then(data => {
            const alertBox = document.getElementById("alertBox");

            // No active alert ? hide box
            if (!data.active) {
                alertBox.style.display = "none";
                return;
            }

            // Active alert ? show box
            alertBox.style.display = "grid";

            document.getElementById("trigger").innerText = data.trigger || "--";
            document.getElementById("sensorValue").innerText = data.value || "--";
            document.getElementById("fireProb").innerText =
                (data.probability !== undefined ? data.probability : "--") + "%";
            document.getElementById("decisionText").innerText = data.decision || "--";

            // Force image refresh (avoid cache)
            const img = document.getElementById("fireImage");
            if (img) {
                img.src = "/static/images/captured.jpg?t=" + new Date().getTime();
            }
        })
        .catch(err => {
            console.error("Dashboard fetch error:", err);
        });
}

function resetMonitoring() {
    fetch("/command", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ cmd: "CONTINUE" })
    })
    .then(() => {
        document.getElementById("alertBox").style.display = "none";
    })
    .catch(err => {
        console.error("Command error:", err);
    });
}

// Auto-refresh every 2 seconds
setInterval(updateDashboard, 2000);

// Initial load
updateDashboard();
