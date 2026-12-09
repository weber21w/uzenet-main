const byId = id => document.getElementById(id);
let turnstileWidget = null;
let turnstileToken = "";

function message(text, kind=""){
	const element = byId("recoveryMsg");
	element.textContent = text;
	element.className = `notice ${kind}`;
}

function turnstileApiReady(){
	return window.turnstile && typeof window.turnstile.render === "function";
}

async function initializeCaptcha(){
	try{
		const response = await fetch("/api/config", {credentials:"include"});
		const config = await response.json();
		if(!response.ok || !config.recovery_available || !config.turnstile_sitekey){
			throw new Error("Account recovery is not configured yet.");
		}
		const deadline = Date.now() + 10000;
		while(!turnstileApiReady() && Date.now() < deadline){
			await new Promise(resolve => setTimeout(resolve, 50));
		}
		if(!turnstileApiReady()) throw new Error("Human verification could not be loaded.");
		const container = byId("turnstileContainer");
		if(!container) throw new Error("Human verification container is missing.");
		turnstileWidget = window.turnstile.render(container, {
			sitekey: config.turnstile_sitekey,
			action: "account_recovery",
			theme: "dark",
			callback: token => { turnstileToken = token; },
			"expired-callback": () => { turnstileToken = ""; }
		});
	}catch(error){
		message(error.message, "error");
		byId("recoveryButton").disabled = true;
	}
}

byId("recoveryForm").addEventListener("submit", async event => {
	event.preventDefault();
	const password = byId("password").value;
	if(password !== byId("confirmPassword").value){
		message("The passwords do not match.", "error");
		return;
	}
	if(!turnstileToken){
		message("Complete the human verification first.", "error");
		return;
	}
	const button = byId("recoveryButton");
	button.disabled = true;
	message("Recovering your account…");
	try{
		const response = await fetch("/api/recover-account", {
			method:"POST",
			headers:{"content-type":"application/json"},
			credentials:"include",
			body:JSON.stringify({
				display_name:byId("recoveryName").value.trim(),
				recovery_code:byId("recoveryCode").value.trim(),
				password,
				turnstile_token:turnstileToken
			})
		});
		const result = await response.json().catch(() => ({}));
		if(!response.ok) throw new Error(result.error || `Recovery failed (${response.status}).`);
		byId("recoveryForm").classList.add("hidden");
		byId("newRecoveryCode").textContent = result.recovery_code;
		byId("newRecoveryBox").classList.remove("hidden");
		message("Password updated and account signed in.", "success");
	}catch(error){
		message(error.message, "error");
		button.disabled = false;
		turnstileToken = "";
		if(window.turnstile && typeof window.turnstile.reset === "function"
			&& turnstileWidget !== null) window.turnstile.reset(turnstileWidget);
	}
});

initializeCaptcha();
